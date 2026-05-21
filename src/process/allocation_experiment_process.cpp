#include "process/allocation_experiment_process.h"

#include "utils/process_deadline_exceeded_error.h"
#include "utils/time_utils.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

// k_initial_generate_slices + k_initial_experiment_step + k_min_task_slice
// + k_initial_random_slices <= k_round_slice_count
constexpr std::uint16_t k_initial_experiment_step = 4;
constexpr std::uint16_t k_max_experiment_step = 8;
constexpr std::uint16_t k_min_task_slice = 1;

enum class experiment_direction {
    generate_heavier,
    guided_heavier,
};

experiment_direction reverse_direction(experiment_direction direction) {
    return direction == experiment_direction::generate_heavier
               ? experiment_direction::guided_heavier
               : experiment_direction::generate_heavier;
}

std::uint16_t max_feasible_step(
    const allocation_plan& plan,
    experiment_direction direction
) {
    return direction == experiment_direction::generate_heavier
               ? static_cast<std::uint16_t>(plan.slices[1] - k_min_task_slice)
               : static_cast<std::uint16_t>(plan.slices[0] - k_min_task_slice);
}

std::uint16_t select_step(
    std::uint16_t max_feasible,
    std::uint16_t desired_step
) {
    const std::uint16_t candidate_step = std::min(max_feasible, desired_step);
    if (candidate_step == desired_step) {
        return candidate_step;
    }

    for (std::uint16_t step = static_cast<std::uint16_t>(desired_step / 2);
         step > 0;
         step = static_cast<std::uint16_t>(step / 2)) {
        if (step <= max_feasible) {
            return step;
        }
    }
    return 0;
}

std::uint16_t update_step_and_direction(
    const allocation_plan& plan,
    experiment_direction& direction,
    std::uint16_t current_step,
    bool success
) {
    const std::uint16_t desired_step = success
                                           ? std::min<std::uint16_t>(
                                                 k_max_experiment_step,
                                                 static_cast<std::uint16_t>(current_step * 2)
                                             )
                                           : static_cast<std::uint16_t>(current_step / 2);
    std::uint16_t next_step = select_step(
        max_feasible_step(plan, direction),
        desired_step
    );
    if (next_step != 0) {
        return next_step;
    }

    direction = reverse_direction(direction);
    next_step = select_step(
        max_feasible_step(plan, direction),
        k_initial_experiment_step
    );
    if (next_step != 0) {
        return next_step;
    }

    direction = reverse_direction(direction);
    return k_initial_experiment_step;
}

}  // namespace

bool allocation_experiment_process::process() {
    if (!base_process::process()) {
        shared.request_shutdown();
        return true;
    }

    std::vector<selector_snapshot_entry> selector_snapshot(
        static_cast<std::size_t>(g_instrumentation_static.leaf_count)
    );
    const std::uint16_t fixed_task3_slice = process_allocation_plan.slices[2];
    experiment_direction direction = experiment_direction::generate_heavier;
    std::uint16_t current_step = k_initial_experiment_step;

    while (true) {
        allocation_plan candidate_plan = process_allocation_plan;
        candidate_plan.slices[2] = fixed_task3_slice;
        const int direction_sign =
            direction == experiment_direction::generate_heavier ? 1 : -1;
        candidate_plan.slices[0] = static_cast<std::uint16_t>(
            static_cast<int>(candidate_plan.slices[0]) + direction_sign * current_step
        );
        candidate_plan.slices[1] = static_cast<std::uint16_t>(
            static_cast<int>(candidate_plan.slices[1]) - direction_sign * current_step
        );

        while (true) {
            if (g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids.empty() ||
                shared.load_covered_all_count() >= target_covered_node_count) {
                shared.request_shutdown();
                return true;
            }

            round_newly_covered_leaf_ids.clear();
            sync_round_covered_state();
            const std::size_t covered_target_count_before_round = round_newly_covered_leaf_ids.size();
            base_slice_unit_ns = shared.load_base_slice_unit_ns();

            guided_iterate_task_runner->export_selector_snapshot(selector_snapshot);
            run_round_result current_result {};
            try {
                current_result = run_round(
                    run_round_request {
                        run_round_mode::comparison_first,
                        process_allocation_plan,
                        selector_snapshot
                    }
                );
            } catch (const process_deadline_exceeded_error&) {
                shared.request_shutdown();
                return true;
            }
            if (!current_result.comparable || covered_target_count_before_round < round_newly_covered_leaf_ids.size()) {
                continue;
            }

            run_round_result candidate_result {};
            try {
                candidate_result = run_round(
                    run_round_request {
                        run_round_mode::comparison_second,
                        candidate_plan,
                        selector_snapshot
                    }
                );
            } catch (const process_deadline_exceeded_error&) {
                shared.request_shutdown();
                return true;
            }
            if (!candidate_result.comparable || covered_target_count_before_round < round_newly_covered_leaf_ids.size()) {
                continue;
            }

            if (candidate_result.comparison_value > current_result.comparison_value) {
                local_plan_version = shared.publish_plan(candidate_plan);
                process_allocation_plan = candidate_plan;
                current_step = update_step_and_direction(
                    process_allocation_plan,
                    direction,
                    current_step,
                    true
                );
            } else {
                current_step = update_step_and_direction(
                    process_allocation_plan,
                    direction,
                    current_step,
                    false
                );
            }
            break;
        }
    }

    return true;
}
