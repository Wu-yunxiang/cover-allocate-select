#include "process/allocation_experiment_process.h"

#include "shared/config.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

constexpr std::uint16_t k_initial_experiment_step = 4;
constexpr std::uint16_t k_max_experiment_step = 8;

enum class experiment_direction {
    generate_heavier,
    guided_heavier,
};

std::uint64_t load_now_ns() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count()
    );
}

experiment_direction reverse_direction(experiment_direction direction) {
    return direction == experiment_direction::generate_heavier
               ? experiment_direction::guided_heavier
               : experiment_direction::generate_heavier;
}

std::uint16_t next_success_step(std::uint16_t step) {
    return step >= k_max_experiment_step
               ? k_max_experiment_step
               : static_cast<std::uint16_t>(step * 2);
}

std::uint16_t next_failure_step(std::uint16_t step) {
    if (step >= 8) {
        return 4;
    }
    if (step == 4) {
        return 2;
    }
    if (step == 2) {
        return 1;
    }
    return 0;
}

bool step_is_feasible(
    const allocation_plan& plan,
    experiment_direction direction,
    std::uint16_t step
) {
    if (direction == experiment_direction::generate_heavier) {
        return plan.slices[1] > step;
    }
    return plan.slices[0] > step;
}

std::uint16_t select_feasible_step(
    const allocation_plan& plan,
    experiment_direction direction,
    std::uint16_t desired_step
) {
    constexpr std::uint16_t k_step_candidates[] = {8, 4, 2, 1};
    for (std::uint16_t candidate_step : k_step_candidates) {
        if (candidate_step > desired_step) {
            continue;
        }
        if (step_is_feasible(plan, direction, candidate_step)) {
            return candidate_step;
        }
    }
    return 0;
}

allocation_plan build_candidate_plan(
    const allocation_plan& current_plan,
    std::uint16_t fixed_task3_slice,
    experiment_direction direction,
    std::uint16_t step
) {
    allocation_plan candidate_plan = current_plan;
    candidate_plan.slices[2] = fixed_task3_slice;
    if (direction == experiment_direction::generate_heavier) {
        candidate_plan.slices[0] = static_cast<std::uint16_t>(candidate_plan.slices[0] + step);
        candidate_plan.slices[1] = static_cast<std::uint16_t>(candidate_plan.slices[1] - step);
        return candidate_plan;
    }

    candidate_plan.slices[0] = static_cast<std::uint16_t>(candidate_plan.slices[0] - step);
    candidate_plan.slices[1] = static_cast<std::uint16_t>(candidate_plan.slices[1] + step);
    return candidate_plan;
}

}  // namespace

void allocation_experiment_process::process() {
    const std::uint64_t process_start_ns = load_now_ns();
    base_process::process();
    if (shared.load_shutdown()) {
        return;
    }

    std::vector<selector_snapshot_entry> selector_snapshot(
        static_cast<std::size_t>(g_instrumentation_static.leaf_count)
    );
    const std::uint16_t fixed_task3_slice = process_allocation_plan.slices[2];
    experiment_direction direction = experiment_direction::generate_heavier;
    std::uint16_t current_step = k_initial_experiment_step;

    const auto should_request_shutdown = [&]() {
        if (shared.load_shutdown()) {
            return true;
        }
        if (g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids.empty()) {
            shared.request_shutdown();
            return true;
        }

        const double coverage_ratio =
            static_cast<double>(shared.load_covered_all_count()) /
            static_cast<double>(g_instrumentation_static.node_count);
        if (coverage_ratio >= g_target_coverage_ratio) {
            shared.request_shutdown();
            return true;
        }

        if (load_now_ns() - process_start_ns >= g_project_time_limit_ns) {
            shared.request_shutdown();
            return true;
        }
        return false;
    };

    while (true) {
        if (should_request_shutdown()) {
            return;
        }

        const std::uint16_t feasible_step =
            select_feasible_step(process_allocation_plan, direction, current_step);
        if (feasible_step == 0) {
            direction = reverse_direction(direction);
            current_step = k_initial_experiment_step;
            continue;
        }

        const allocation_plan candidate_plan = build_candidate_plan(
            process_allocation_plan,
            fixed_task3_slice,
            direction,
            feasible_step
        );

        while (true) {
            if (should_request_shutdown()) {
                return;
            }

            guided_iterate_task_runner->export_selector_snapshot(selector_snapshot);
            const run_round_result current_result = run_round(
                run_round_request {
                    run_round_mode::comparison_first,
                    process_allocation_plan,
                    selector_snapshot
                }
            );
            if (should_request_shutdown()) {
                return;
            }

            const run_round_result candidate_result = run_round(
                run_round_request {
                    run_round_mode::comparison_second,
                    candidate_plan,
                    selector_snapshot
                }
            );
            if (should_request_shutdown()) {
                return;
            }

            if (!current_result.comparable || !candidate_result.comparable) {
                continue;
            }

            if (candidate_result.comparison_value > current_result.comparison_value) {
                local_plan_version = shared.publish_plan(candidate_plan);
                process_allocation_plan = candidate_plan;
                current_step = next_success_step(feasible_step);
            } else {
                const std::uint16_t next_step = next_failure_step(feasible_step);
                if (next_step == 0) {
                    direction = reverse_direction(direction);
                    current_step = k_initial_experiment_step;
                } else {
                    current_step = next_step;
                }
            }
            break;
        }
    }
}
