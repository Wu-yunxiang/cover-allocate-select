#include "process/base_process/base_process.h"

#include "instrumentation/function_execution_state.h"
#include "utils/seed_generator.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>

base_process::base_process(
    shared_state& shared_state_ref,
    generate_evaluate_shared_state& shared_generate_state_ref,
    std::uint64_t process_seed,
    std::uint32_t process_id
)
    : shared(shared_state_ref),
      shared_generate(shared_generate_state_ref),
      process_id(process_id),
      optimizer_instance(
          __function_under_cover_entry,
          static_cast<std::size_t>(g_instrumentation_static.parameter_count)
      ),
      leaf_threshold_state(
          shared_generate,
          g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids,
          g_instrumentation_static.leaf_slot_by_node_id,
          static_cast<std::size_t>(g_instrumentation_static.leaf_count)
      ) {
    g_function_execution_state.initialize(
        static_cast<std::uint32_t>(g_instrumentation_static.node_count),
        static_cast<std::uint32_t>(g_instrumentation_static.leaf_count)
    );
    g_seed_generator = new seed_generator(process_seed);

    const std::size_t leaf_count = static_cast<std::size_t>(g_instrumentation_static.leaf_count);
    round_newly_covered_leaf_ids.reserve(leaf_count);
    current_uncovered_target_history.reserve(leaf_count);
    target_history_deltas.reserve(leaf_count);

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

void base_process::sync_round_covered_targets() {
    round_newly_covered_leaf_ids.clear();
    shared.load_newly_covered_leaf_ids_since(
        last_seen_covered_leaf_count,
        round_newly_covered_leaf_ids
    );
    g_instrumentation_runtime.erase_covered_leaves(
        round_newly_covered_leaf_ids,
        g_instrumentation_static
    );
    last_seen_covered_leaf_count += static_cast<std::uint64_t>(round_newly_covered_leaf_ids.size());
}

run_round_result base_process::run_round(const run_round_request& request) {
    if (request.mode != run_round_mode::comparison_second) {
        sync_round_covered_targets();
    }
    const std::size_t covered_target_count_before_round = round_newly_covered_leaf_ids.size();

    leaf_threshold_state.generate_slice_ratio = request.plan.slices[0];
    leaf_threshold_state.guided_slice_ratio = request.plan.slices[1];

    base_slice_unit_ns = shared.load_base_slice_unit_ns();
    const std::uint64_t generate_time_limit_ns =
        base_slice_unit_ns * static_cast<std::uint64_t>(request.plan.slices[0]);
    std::uint64_t guided_time_limit_ns =
        base_slice_unit_ns * static_cast<std::uint64_t>(request.plan.slices[1]);
    const std::uint64_t self_iterate_time_limit_ns =
        base_slice_unit_ns * static_cast<std::uint64_t>(request.plan.slices[2]);

    need_larger_time_slice_unit = false;
    run_generate_phase(generate_time_limit_ns, guided_time_limit_ns);
    for (std::uint32_t leaf_id : g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids) {
        leaf_threshold_state.best_target_count_by_slot[
            g_instrumentation_static.leaf_slot_by_node_id[leaf_id]
        ] = 0;
    }
    run_guided_phase(guided_time_limit_ns, request.mode, request.selector_snapshot);
    run_self_iterate_phase(self_iterate_time_limit_ns);
    if (need_larger_time_slice_unit) {
        shared.try_double_base_slice_unit_ns(base_slice_unit_ns);
    }

    if (request.mode == run_round_mode::normal) {
        return run_round_result {};
    }

    return run_round_result {
        !need_larger_time_slice_unit &&
            !force_large_thresholds_next_round &&
            round_newly_covered_leaf_ids.size() == covered_target_count_before_round,
        guided_iterate_task_runner->compute_comparison_value(request.selector_snapshot)
    };
}

void base_process::update_leaf_thresholds_for_round() {
    if (force_large_thresholds_next_round) {
        leaf_threshold_state.fill_large_thresholds();
        force_large_thresholds_next_round = false;
        return;
    }

    if (!generate_evaluate_task_runner->collection_phase_completed() &&
        !g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids.empty() &&
        (leaf_threshold_state.generate_elapsed_ns == 0 ||
         leaf_threshold_state.guided_elapsed_ns == 0 ||
         leaf_threshold_state.generated_input_count == 0 ||
         leaf_threshold_state.generate_slice_ratio == 0 ||
         leaf_threshold_state.guided_slice_ratio == 0)) {
        std::fprintf(stderr, "invalid threshold stats before finalize\n");
        assert(false && "invalid threshold stats before finalize");
    }
    leaf_threshold_state.update_current_uncovered_leaf_thresholds();
}

void base_process::run_generate_phase(
    std::uint64_t time_limit_ns,
    std::uint64_t& guided_time_limit_ns
) {
    generate_evaluate_task_runner->update_covered_targets(round_newly_covered_leaf_ids);
    if (generate_evaluate_task_runner->collection_phase_completed()) {
        update_leaf_thresholds_for_round();
    }

    const generate_run_result run_result = generate_evaluate_task_runner->run(
        generate_run_request {
            time_limit_ns,
            leaf_threshold_state.load_leaf_thresholds_by_slot(),
            [this]() { update_leaf_thresholds_for_round(); }
        },
        need_larger_time_slice_unit
    );
    leaf_threshold_state.generate_elapsed_ns = run_result.elapsed_ns;
    leaf_threshold_state.generated_input_count = run_result.generated_input_count_delta;
    if (run_result.collection_finished_this_round) {
        guided_time_limit_ns = std::max<std::uint64_t>(
            1,
            run_result.elapsed_ns *
                static_cast<std::uint64_t>(leaf_threshold_state.guided_slice_ratio) /
                static_cast<std::uint64_t>(leaf_threshold_state.generate_slice_ratio)
        );
    }
}

void base_process::run_guided_phase(
    std::uint64_t time_limit_ns,
    run_round_mode mode,
    const std::vector<selector_snapshot_entry>& selector_snapshot
) {
    const bool load_history_before_run = mode != run_round_mode::comparison_second;
    const bool refresh_history_base_before_run = mode != run_round_mode::comparison_second;
    const bool commit_history_after_run = mode == run_round_mode::normal;

    if (load_history_before_run) {
        const std::vector<std::uint32_t>& current_uncovered_leaf_ids =
            g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids;
        shared.load_target_history(current_uncovered_leaf_ids, current_uncovered_target_history);
    }

    guided_iterate_task_runner->prepare_for_run(
        round_newly_covered_leaf_ids,
        current_uncovered_target_history,
        selector_snapshot,
        refresh_history_base_before_run
    );

    const guided_iterate_run_result run_result = guided_iterate_task_runner->run(
        time_limit_ns,
        need_larger_time_slice_unit,
        leaf_threshold_state.best_target_count_by_slot,
        round_newly_covered_leaf_ids
    );
    if (commit_history_after_run) {
        guided_iterate_task_runner->commit_history_updates(target_history_deltas);
        shared.update_target_history_batch(target_history_deltas);
    }

    leaf_threshold_state.guided_elapsed_ns = run_result.elapsed_ns;
    leaf_threshold_state.select_call_count = run_result.guided_iterate_count_delta;
    if (run_result.no_selectable_target) {
        force_large_thresholds_next_round = true;
    }
}

void base_process::run_self_iterate_phase(std::uint64_t time_limit_ns) {
    self_iterate_task_runner->run(
        time_limit_ns,
        need_larger_time_slice_unit
    );
}

void base_process::process() {
    shared.refresh_plan_if_changed(local_plan_version, process_allocation_plan);
    const std::vector<selector_snapshot_entry> empty_selector_snapshot(
        static_cast<std::size_t>(g_instrumentation_static.leaf_count)
    );

    while (!shared.load_shutdown() &&
           !g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids.empty()) {
        if (shared.load_experiment_mode_enabled()) {
            if (!generate_evaluate_task_runner->collection_phase_completed()) {
                if (leaf_threshold_state.generate_elapsed_ns == 0 ||
                    leaf_threshold_state.guided_elapsed_ns == 0 ||
                    leaf_threshold_state.generated_input_count == 0 ||
                    leaf_threshold_state.generate_slice_ratio == 0 ||
                    leaf_threshold_state.guided_slice_ratio == 0) {
                    std::fprintf(stderr, "invalid threshold stats before finalize\n");
                    assert(false && "invalid threshold stats before finalize");
                }
                update_leaf_thresholds_for_round();
                generate_evaluate_task_runner->finalize_collection_phase(
                    leaf_threshold_state.load_leaf_thresholds_by_slot()
                );
            }
            guided_iterate_task_runner->enter_experiment_mode();
            return;
        }

        const std::uint64_t now_ns = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()
            ).count()
        );
        if (shared.try_enable_experiment_mode(now_ns)) {
            if (!generate_evaluate_task_runner->collection_phase_completed()) {
                if (leaf_threshold_state.generate_elapsed_ns == 0 ||
                    leaf_threshold_state.guided_elapsed_ns == 0 ||
                    leaf_threshold_state.generated_input_count == 0 ||
                    leaf_threshold_state.generate_slice_ratio == 0 ||
                    leaf_threshold_state.guided_slice_ratio == 0) {
                    std::fprintf(stderr, "invalid threshold stats before finalize\n");
                    assert(false && "invalid threshold stats before finalize");
                }
                update_leaf_thresholds_for_round();
                generate_evaluate_task_runner->finalize_collection_phase(
                    leaf_threshold_state.load_leaf_thresholds_by_slot()
                );
            }
            guided_iterate_task_runner->enter_experiment_mode();
            return;
        }

        run_round(
            run_round_request {
                run_round_mode::normal,
                process_allocation_plan,
                empty_selector_snapshot
            }
        );
    }
}
