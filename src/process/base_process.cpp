#include "process/base_process.h"

#include "task/generate_evaluate/generate_evaluate_constants.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>

namespace {

enum class component_seed_tag : std::uint64_t {
    generate_input = 0x1001ULL,
    guided_task = 0x1002ULL,
    self_input = 0x1003ULL,
};

std::uint64_t splitmix64(std::uint64_t value) {
    value += 0x9E3779B97F4A7C15ULL;
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31);
}

std::uint64_t derive_component_seed(
    std::uint64_t root_seed,
    std::uint32_t process_id,
    component_seed_tag tag
) {
    return splitmix64(
        root_seed ^
        (static_cast<std::uint64_t>(process_id) << 32) ^
        static_cast<std::uint64_t>(tag)
    );
}

std::vector<std::uint8_t> build_weighted_schedule(const allocation_plan& plan) {
    const std::uint32_t total_weight =
        static_cast<std::uint32_t>(plan.slices[0]) +
        static_cast<std::uint32_t>(plan.slices[1]) +
        static_cast<std::uint32_t>(plan.slices[2]);
    std::vector<std::uint8_t> schedule;
    schedule.reserve(total_weight);
    if (total_weight == 0) {
        return schedule;
    }

    std::int64_t current_weights[3] {0, 0, 0};
    for (std::uint32_t index = 0; index < total_weight; ++index) {
        std::uint32_t best_task = 0;
        bool found_best = false;
        for (std::uint32_t task_id = 0; task_id < 3; ++task_id) {
            if (plan.slices[task_id] == 0) {
                continue;
            }

            current_weights[task_id] += plan.slices[task_id];
            if (!found_best || current_weights[task_id] > current_weights[best_task]) {
                best_task = task_id;
                found_best = true;
            }
        }

        current_weights[best_task] -= total_weight;
        schedule.push_back(static_cast<std::uint8_t>(best_task));
    }

    return schedule;
}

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
    std::uint64_t root_seed,
    std::uint32_t process_id
)
    : shared(shared_state_ref),
      shared_generate(shared_generate_state_ref),
      local_counters {},
      generate_input_generator(
          derive_component_seed(root_seed, process_id, component_seed_tag::generate_input),
          static_cast<std::size_t>(g_instrumentation_static.parameter_count)
      ),
      self_iterate_input_generator(
          derive_component_seed(root_seed, process_id, component_seed_tag::self_input),
          static_cast<std::size_t>(g_instrumentation_static.parameter_count)
      ),
      optimizer_instance(
          __function_under_cover_entry,
          static_cast<std::size_t>(g_instrumentation_static.parameter_count)
      ),
      runtime_synced_from_shared(g_instrumentation_runtime),
      runtime_for_current_round(g_instrumentation_runtime),
      generate_evaluate_task_runner(
          shared_generate_state_ref,
          g_instrumentation_static,
          runtime_for_current_round,
          generate_input_generator,
          static_cast<coverage_updater&>(*this),
          local_counters.generated_count,
          process_id
      ),
      guided_iterate_task_runner(
          generate_evaluate_task_runner,
          optimizer_instance,
          g_instrumentation_static,
          runtime_for_current_round,
          derive_component_seed(root_seed, process_id, component_seed_tag::guided_task),
          local_counters.guided_iterate_count
      ),
      self_iterate_task_runner(
          self_iterate_input_generator,
          optimizer_instance,
          runtime_for_current_round.uncovered_leaf_ids.leaf_ids,
          derive_component_seed(root_seed, process_id, component_seed_tag::self_input),
          local_counters.self_iterate_count
      ),
      local_process_id(process_id),
      round_newly_covered_all_flags_by_node_id(
          static_cast<std::size_t>(g_instrumentation_static.node_count),
          0
      ),
      last_round_greedy_pick_count_by_leaf_slot(
          static_cast<std::size_t>(g_instrumentation_static.leaf_count),
          0
      ) {}

void base_process::load_non_experiment_plan_once() {
    std::uint64_t local_plan_version = std::numeric_limits<std::uint64_t>::max();
    shared.refresh_plan_if_changed(local_plan_version, non_experiment_plan);
    build_non_experiment_schedule();
}

void base_process::build_non_experiment_schedule() {
    non_experiment_schedule = build_weighted_schedule(non_experiment_plan);
}

void base_process::sync_shared_covered_into_runtime_baseline() {
    std::vector<std::uint32_t> newly_covered_leaf_ids;
    shared.load_newly_covered_leaf_ids_since(last_seen_covered_leaf_count, newly_covered_leaf_ids);
    if (newly_covered_leaf_ids.empty()) {
        return;
    }

    runtime_synced_from_shared.erase_covered_leaves(newly_covered_leaf_ids, g_instrumentation_static);
    generate_evaluate_task_runner.update_covered_targets(newly_covered_leaf_ids);
    guided_pending_covered_leaf_ids.insert(
        guided_pending_covered_leaf_ids.end(),
        newly_covered_leaf_ids.begin(),
        newly_covered_leaf_ids.end()
    );
    last_seen_covered_leaf_count += static_cast<std::uint64_t>(newly_covered_leaf_ids.size());
}

void base_process::clear_round_new_coverage() {
    for (std::uint32_t node_id : round_newly_covered_all_ids) {
        round_newly_covered_all_flags_by_node_id[node_id] = 0;
    }
    round_newly_covered_all_ids.clear();
    round_newly_covered_leaf_ids.clear();
}

void base_process::clear_guided_pending_covered() {
    guided_pending_covered_leaf_ids.clear();
}

void base_process::handle_base_slice_feedback(
    bool need_larger_base_slice,
    std::uint64_t observed_base_slice_unit_ns
) {
    if (!need_larger_base_slice) {
        return;
    }

    shared.try_double_base_slice_unit_ns(observed_base_slice_unit_ns);
}

std::vector<double> base_process::build_uncovered_leaf_thresholds(bool force_large_thresholds) const {
    std::vector<double> uncovered_leaf_thresholds(
        static_cast<std::size_t>(g_instrumentation_static.leaf_count),
        k_invalid_threshold
    );
    const std::vector<std::uint32_t>& current_uncovered_leaf_ids =
        runtime_for_current_round.uncovered_leaf_ids.leaf_ids;
    if (current_uncovered_leaf_ids.empty()) {
        return uncovered_leaf_thresholds;
    }

    if (force_large_thresholds) {
        std::fill(
            uncovered_leaf_thresholds.begin(),
            uncovered_leaf_thresholds.end(),
            k_padding_score
        );
        return uncovered_leaf_thresholds;
    }

    if (!generate_evaluate_task_runner.collection_phase_completed()) {
        return uncovered_leaf_thresholds;
    }

    const double current_uncovered_count =
        last_round_uncovered_leaf_count == 0
            ? 1.0
            : static_cast<double>(last_round_uncovered_leaf_count);
    const double generate_slices_current =
        std::max<std::uint16_t>(non_experiment_plan.slices[0], 1);
    const double guided_slices_current =
        std::max<std::uint16_t>(non_experiment_plan.slices[1], 1);
    const double generate_slices_next = std::max<std::uint16_t>(non_experiment_plan.slices[0], 1);
    const double guided_slices_next = std::max<std::uint16_t>(non_experiment_plan.slices[1], 1);
    const double expected_supply_next = std::max(
        1.0,
        static_cast<double>(last_round_generated_input_count) *
            generate_slices_next / generate_slices_current
    );

    for (std::uint32_t leaf_id : current_uncovered_leaf_ids) {
        const std::uint32_t leaf_slot = g_instrumentation_static.leaf_slot_by_node_id[leaf_id];
        const double pressure =
            static_cast<double>(last_round_random_attempt_count) * 2.0 / current_uncovered_count +
            static_cast<double>(last_round_greedy_pick_count_by_leaf_slot[leaf_slot]) / 2.0;
        const double expected_demand_next =
            pressure * guided_slices_next / guided_slices_current;
        const double percentile = std::clamp(
            expected_demand_next / expected_supply_next,
            0.0,
            1.0
        );
        uncovered_leaf_thresholds[leaf_slot] =
            shared_generate.query_threshold_by_percentile(leaf_slot, percentile);
    }

    return uncovered_leaf_thresholds;
}

void base_process::update_new_coverage(
    const std::vector<std::uint32_t>& newly_covered_all_ids,
    const std::vector<std::uint32_t>& newly_covered_leaf_ids
) {
    std::vector<std::uint32_t> fresh_local_leaf_ids;
    fresh_local_leaf_ids.reserve(newly_covered_leaf_ids.size());
    for (std::uint32_t leaf_id : newly_covered_leaf_ids) {
        if (runtime_for_current_round.uncovered_leaf_ids.leaf_position_by_node_id[leaf_id] ==
            k_invalid_node_id) {
            continue;
        }

        fresh_local_leaf_ids.push_back(leaf_id);
    }

    shared.mark_covered_all_and_append_leaf(
        newly_covered_all_ids,
        fresh_local_leaf_ids,
        load_now_ns()
    );

    if (!fresh_local_leaf_ids.empty()) {
        runtime_for_current_round.erase_covered_leaves(
            fresh_local_leaf_ids,
            g_instrumentation_static
        );
        generate_evaluate_task_runner.update_covered_targets(fresh_local_leaf_ids);
        round_newly_covered_leaf_ids.insert(
            round_newly_covered_leaf_ids.end(),
            fresh_local_leaf_ids.begin(),
            fresh_local_leaf_ids.end()
        );
        guided_pending_covered_leaf_ids.insert(
            guided_pending_covered_leaf_ids.end(),
            fresh_local_leaf_ids.begin(),
            fresh_local_leaf_ids.end()
        );
    }

    for (std::uint32_t node_id : newly_covered_all_ids) {
        if (round_newly_covered_all_flags_by_node_id[node_id] != 0) {
            continue;
        }

        round_newly_covered_all_flags_by_node_id[node_id] = 1;
        round_newly_covered_all_ids.push_back(node_id);
    }
}

void base_process::process() {
    load_non_experiment_plan_once();
    if (non_experiment_schedule.empty()) {
        return;
    }

    while (!shared.load_shutdown()) {
        sync_shared_covered_into_runtime_baseline();

        const std::uint64_t now_ns = load_now_ns();
        if (shared.load_experiment_mode_enabled()) {
            return;
        }
        if (shared.try_enable_experiment_mode(now_ns)) {
            return;
        }

        runtime_for_current_round = runtime_synced_from_shared;
        clear_round_new_coverage();

        const std::uint64_t base_slice_unit_ns = shared.load_base_slice_unit_ns();
        const bool force_large_thresholds_for_round = force_large_thresholds_next_round;
        force_large_thresholds_next_round = false;

        const std::uint64_t current_round_uncovered_leaf_count =
            static_cast<std::uint64_t>(runtime_for_current_round.uncovered_leaf_ids.leaf_ids.size());
        std::uint64_t current_round_generated_input_count = 0;
        std::uint64_t current_round_random_attempt_count = 0;
        std::uint32_t guided_slices_to_skip = 0;

        const auto run_guided_with_budget =
            [&](std::uint64_t time_limit_ns) -> guided_iterate_run_result {
                const std::vector<std::uint32_t>& current_uncovered_leaf_ids =
                    runtime_for_current_round.uncovered_leaf_ids.leaf_ids;
                shared.load_target_history(current_uncovered_leaf_ids, target_history_snapshot);
                guided_iterate_task_runner.prepare_for_run(
                    guided_pending_covered_leaf_ids,
                    target_history_snapshot
                );
                clear_guided_pending_covered();

                bool need_larger_base_slice = false;
                const bool had_uncovered_before_run =
                    !runtime_for_current_round.uncovered_leaf_ids.leaf_ids.empty();
                const guided_iterate_run_result run_result =
                    guided_iterate_task_runner.run(time_limit_ns, need_larger_base_slice);
                guided_iterate_task_runner.commit_history_updates(guided_history_deltas_buffer);
                shared.update_target_history_batch(guided_history_deltas_buffer);
                handle_base_slice_feedback(need_larger_base_slice, base_slice_unit_ns);
                current_round_random_attempt_count += run_result.guided_iterate_count_delta;

                if (had_uncovered_before_run &&
                    run_result.end_reason == guided_iterate_run_end_reason::no_selectable_target) {
                    if (!force_large_thresholds_next_round) {
                        std::cerr
                            << "guided_iterate_task stopped with no selectable target while uncovered "
                               "leaves still existed; next round will use a large threshold.\n";
                    }
                    force_large_thresholds_next_round = true;
                }

                return run_result;
            };

        for (std::uint8_t task_id : non_experiment_schedule) {
            if (shared.load_shutdown()) {
                return;
            }

            if (task_id == 0) {
                const std::vector<double> uncovered_leaf_thresholds =
                    build_uncovered_leaf_thresholds(force_large_thresholds_for_round);
                bool need_larger_base_slice = false;
                const generate_run_result run_result = generate_evaluate_task_runner.run(
                    generate_run_request {
                        base_slice_unit_ns,
                        uncovered_leaf_thresholds
                    },
                    need_larger_base_slice
                );
                handle_base_slice_feedback(need_larger_base_slice, base_slice_unit_ns);
                current_round_generated_input_count += run_result.generated_input_count_delta;

                if (run_result.end_reason == generate_run_end_reason::first_run_collection_finished &&
                    non_experiment_plan.slices[1] != 0) {
                    const std::uint64_t guided_budget_ns = std::max<std::uint64_t>(
                        1,
                        run_result.elapsed_ns * static_cast<std::uint64_t>(non_experiment_plan.slices[1]) /
                            std::max<std::uint16_t>(non_experiment_plan.slices[0], 1)
                    );
                    run_guided_with_budget(guided_budget_ns);
                    guided_slices_to_skip += 1;
                }
                continue;
            }

            if (task_id == 1) {
                if (guided_slices_to_skip != 0) {
                    guided_slices_to_skip -= 1;
                    continue;
                }

                run_guided_with_budget(base_slice_unit_ns);
                continue;
            }

            bool need_larger_base_slice = false;
            self_iterate_task_runner.run(base_slice_unit_ns, need_larger_base_slice);
            handle_base_slice_feedback(need_larger_base_slice, base_slice_unit_ns);
        }

        last_round_uncovered_leaf_count = current_round_uncovered_leaf_count;
        last_round_generated_input_count = current_round_generated_input_count;
        last_round_random_attempt_count = current_round_random_attempt_count;
        std::fill(
            last_round_greedy_pick_count_by_leaf_slot.begin(),
            last_round_greedy_pick_count_by_leaf_slot.end(),
            0
        );
    }
}
