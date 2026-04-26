#include "process/base_process.h"

#include "instrumentation/function_execution_state.h"
#include "task/generate_evaluate/generate_evaluate_constants.h"
#include "utils/seed_generator.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>

namespace {

std::uint64_t load_now_ns() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count()
    );
}

}  // namespace

base_process::base_process(
    shared_state& shared_state_ref,
    generate_evaluate_shared_state& shared_generate_state_ref,
    std::uint64_t process_seed,
    std::uint32_t process_id
)
    : shared(shared_state_ref),
      shared_generate(shared_generate_state_ref),
      process_id(process_id),
      local_counters(),
      optimizer_instance(
          __function_under_cover_entry,
          static_cast<std::size_t>(g_instrumentation_static.parameter_count)
      ) {
    g_function_execution_state.initialize(
        static_cast<std::uint32_t>(g_instrumentation_static.node_count),
        static_cast<std::uint32_t>(g_instrumentation_static.leaf_count)
    );
    g_seed_generator = new seed_generator(process_seed);

    const std::size_t leaf_count = static_cast<std::size_t>(g_instrumentation_static.leaf_count);
    round_newly_covered_leaf_ids.reserve(leaf_count);
    leaf_thresholds_by_slot.assign(leaf_count, k_invalid_threshold);
    round_best_target_count_by_slot.assign(leaf_count, 0);
    last_round_best_target_count_by_slot.assign(leaf_count, 0);

    generator = std::make_unique<input_generator>(
        g_seed_generator->next_seed(),
        static_cast<std::size_t>(g_instrumentation_static.parameter_count)
    );
    generate_evaluate_task_runner = std::make_unique<generate_evaluate_task>(
        shared_generate,
        *generator,
        local_counters.generated_count,
        process_id
    );
    guided_iterate_task_runner = std::make_unique<guided_iterate_task>(
        *generate_evaluate_task_runner,
        optimizer_instance,
        local_counters.guided_iterate_count
    );
    self_iterate_task_runner = std::make_unique<self_iterate_task>(
        *generator,
        optimizer_instance,
        local_counters.self_iterate_count
    );
    g_coverage_updater = new coverage_updater(shared, round_newly_covered_leaf_ids);
}

void base_process::load_process_allocation_plan() {
    std::uint64_t local_plan_version = std::numeric_limits<std::uint64_t>::max();
    shared.refresh_plan_if_changed(local_plan_version, process_allocation_plan);
}

void base_process::sync_shared_covered_into_runtime() {
    std::vector<std::uint32_t> newly_covered_leaf_ids;
    shared.load_newly_covered_leaf_ids_since(last_seen_covered_leaf_count, newly_covered_leaf_ids);
    if (newly_covered_leaf_ids.empty()) {
        return;
    }

    g_instrumentation_runtime.erase_covered_leaves(newly_covered_leaf_ids, g_instrumentation_static);
    generate_evaluate_task_runner->update_covered_targets(newly_covered_leaf_ids);
    round_newly_covered_leaf_ids.insert(
        round_newly_covered_leaf_ids.end(),
        newly_covered_leaf_ids.begin(),
        newly_covered_leaf_ids.end()
    );
    last_seen_covered_leaf_count += static_cast<std::uint64_t>(newly_covered_leaf_ids.size());
}

bool base_process::handle_experiment_transition(std::uint64_t now_ns) {
    if (!shared.load_experiment_mode_enabled() &&
        !shared.try_enable_experiment_mode(now_ns)) {
        return false;
    }

    guided_iterate_task_runner->enter_experiment_mode();
    return true;
}

void base_process::rebuild_leaf_thresholds_for_round() {
    std::fill(
        leaf_thresholds_by_slot.begin(),
        leaf_thresholds_by_slot.end(),
        k_invalid_threshold
    );

    const std::vector<std::uint32_t>& current_uncovered_leaf_ids =
        g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids;
    if (current_uncovered_leaf_ids.empty()) {
        return;
    }

    if (force_large_thresholds_next_round) {
        std::fill(
            leaf_thresholds_by_slot.begin(),
            leaf_thresholds_by_slot.end(),
            k_padding_score
        );
        return;
    }

    if (!generate_evaluate_task_runner->collection_phase_completed()) {
        return;
    }

    const std::uint16_t generate_slice_ratio = process_allocation_plan.slices[0];
    const std::uint16_t guided_slice_ratio = process_allocation_plan.slices[1];
    if (generate_slice_ratio == 0 || guided_slice_ratio == 0) {
        return;
    }

    if (last_round_generate_elapsed_ns == 0 ||
        last_round_guided_elapsed_ns == 0 ||
        last_round_generated_input_count == 0 ||
        last_round_uncovered_leaf_count == 0) {
        return;
    }

    const double select_calls_per_uncovered_leaf =
        static_cast<double>(last_round_select_call_count) /
        static_cast<double>(last_round_uncovered_leaf_count);
    const double guided_slice_per_ns =
        static_cast<double>(guided_slice_ratio) /
        static_cast<double>(last_round_guided_elapsed_ns);
    const double generate_slice_per_ns =
        static_cast<double>(generate_slice_ratio) /
        static_cast<double>(last_round_generate_elapsed_ns);

    if (guided_slice_per_ns == 0.0 || generate_slice_per_ns == 0.0) {
        return;
    }

    for (std::uint32_t leaf_id : current_uncovered_leaf_ids) {
        const std::uint32_t leaf_slot = g_instrumentation_static.leaf_slot_by_node_id[leaf_id];
        const double best_target_count =
            static_cast<double>(last_round_best_target_count_by_slot[leaf_slot]);
        const double percentile = std::clamp(
            ((select_calls_per_uncovered_leaf * 2.0 + best_target_count / 2.0) /
             static_cast<double>(last_round_generated_input_count)) *
                guided_slice_per_ns / generate_slice_per_ns,
            0.0,
            1.0
        );
        leaf_thresholds_by_slot[leaf_slot] =
            shared_generate.query_threshold_by_percentile(leaf_slot, percentile);
    }
}

generate_run_result base_process::run_generate_phase(
    std::uint64_t time_limit_ns,
    std::uint64_t base_slice_unit_ns
) {
    phase_requested_larger_base_slice = false;
    const generate_run_result run_result = generate_evaluate_task_runner->run(
        generate_run_request {
            time_limit_ns,
            leaf_thresholds_by_slot
        },
        phase_requested_larger_base_slice
    );
    if (phase_requested_larger_base_slice) {
        shared.try_double_base_slice_unit_ns(base_slice_unit_ns);
    }

    return run_result;
}

guided_iterate_run_result base_process::run_guided_phase(
    std::uint64_t time_limit_ns,
    std::uint64_t base_slice_unit_ns
) {
    const std::vector<std::uint32_t>& current_uncovered_leaf_ids =
        g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids;
    shared.load_target_history(current_uncovered_leaf_ids, target_history_snapshot);
    guided_iterate_task_runner->prepare_for_run(
        round_newly_covered_leaf_ids,
        target_history_snapshot
    );

    phase_requested_larger_base_slice = false;
    const bool had_uncovered_leaf_before_run = !current_uncovered_leaf_ids.empty();
    const guided_iterate_run_result run_result = guided_iterate_task_runner->run(
        time_limit_ns,
        phase_requested_larger_base_slice,
        round_best_target_count_by_slot
    );
    guided_iterate_task_runner->commit_history_updates(guided_history_deltas_buffer);
    shared.update_target_history_batch(guided_history_deltas_buffer);
    if (phase_requested_larger_base_slice) {
        shared.try_double_base_slice_unit_ns(base_slice_unit_ns);
    }

    if (had_uncovered_leaf_before_run &&
        run_result.end_reason == guided_iterate_run_end_reason::no_selectable_target) {
        force_large_thresholds_next_round = true;
    }
    return run_result;
}

self_iterate_run_result base_process::run_self_iterate_phase(
    std::uint64_t time_limit_ns,
    std::uint64_t base_slice_unit_ns
) {
    phase_requested_larger_base_slice = false;
    const self_iterate_run_result run_result = self_iterate_task_runner->run(
        time_limit_ns,
        phase_requested_larger_base_slice
    );
    if (phase_requested_larger_base_slice) {
        shared.try_double_base_slice_unit_ns(base_slice_unit_ns);
    }
    return run_result;
}

void base_process::process() {
    load_process_allocation_plan();
    if (process_allocation_plan.slices[0] == 0 &&
        process_allocation_plan.slices[1] == 0 &&
        process_allocation_plan.slices[2] == 0) {
        return;
    }

    while (!shared.load_shutdown()) {
        round_newly_covered_leaf_ids.clear();
        sync_shared_covered_into_runtime();

        const std::uint64_t now_ns = load_now_ns();
        if (handle_experiment_transition(now_ns)) {
            return;
        }

        const std::uint64_t round_uncovered_leaf_count =
            static_cast<std::uint64_t>(g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids.size());
        std::fill(
            round_best_target_count_by_slot.begin(),
            round_best_target_count_by_slot.end(),
            0
        );

        const std::uint64_t base_slice_unit_ns = shared.load_base_slice_unit_ns();
        const std::uint64_t generate_time_limit_ns =
            base_slice_unit_ns * static_cast<std::uint64_t>(process_allocation_plan.slices[0]);
        std::uint64_t guided_time_limit_ns =
            base_slice_unit_ns * static_cast<std::uint64_t>(process_allocation_plan.slices[1]);
        const std::uint64_t self_iterate_time_limit_ns =
            base_slice_unit_ns * static_cast<std::uint64_t>(process_allocation_plan.slices[2]);
        generate_run_result generate_run_result {};

        if (process_allocation_plan.slices[0] != 0) {
            rebuild_leaf_thresholds_for_round();
            force_large_thresholds_next_round = false;

            generate_run_result = run_generate_phase(
                generate_time_limit_ns,
                base_slice_unit_ns
            );
            if (generate_run_result.end_reason ==
                    generate_run_end_reason::first_run_collection_finished &&
                process_allocation_plan.slices[0] != 0 &&
                process_allocation_plan.slices[1] != 0) {
                guided_time_limit_ns = std::max<std::uint64_t>(
                    1,
                    generate_run_result.elapsed_ns *
                        static_cast<std::uint64_t>(process_allocation_plan.slices[1]) /
                        static_cast<std::uint64_t>(process_allocation_plan.slices[0])
                );
            }
        }

        if (shared.load_shutdown()) {
            return;
        }

        if (process_allocation_plan.slices[1] != 0) {
            const guided_iterate_run_result guided_run_result = run_guided_phase(
                guided_time_limit_ns,
                base_slice_unit_ns
            );
            if (guided_run_result.end_reason !=
                guided_iterate_run_end_reason::no_selectable_target) {
                last_round_generate_elapsed_ns = generate_run_result.elapsed_ns;
                last_round_guided_elapsed_ns = guided_run_result.elapsed_ns;
                last_round_generated_input_count =
                    generate_run_result.generated_input_count_delta;
                last_round_select_call_count = guided_run_result.guided_iterate_count_delta;
                last_round_uncovered_leaf_count = round_uncovered_leaf_count;
                last_round_best_target_count_by_slot = round_best_target_count_by_slot;
            }
        }

        if (shared.load_shutdown()) {
            return;
        }

        if (process_allocation_plan.slices[2] != 0) {
            run_self_iterate_phase(self_iterate_time_limit_ns, base_slice_unit_ns);
        }
    }
}
