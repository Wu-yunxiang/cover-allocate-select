#include "task/guided_iterate/guided_iterate_task.h"

#include "task/generate_evaluate/generate_evaluate_task.h"

#include <vector>

namespace {

std::uint64_t derive_selector_seed(std::uint64_t task_seed) {
    std::uint64_t value = task_seed + 0x9E3779B97F4A7C15ULL;
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31);
}

}

guided_iterate_task::guided_iterate_task(
    generate_evaluate_task& generate_evaluate_task_ref,
    optimizer& optimizer_ref,
    const instrumentation_static_state& instrumentation_static_ref,
    const instrumentation_runtime_state& instrumentation_runtime_ref,
    std::uint64_t task_seed,
    std::uint64_t& guided_iterate_count_ref
)
    : generate_evaluate_task_instance(generate_evaluate_task_ref),
      optimizer_instance(optimizer_ref),
      decision_selector_instance(
          instrumentation_runtime_ref.uncovered_leaf_ids.leaf_ids,
          instrumentation_static_ref.leaf_node_ids,
          instrumentation_static_ref.leaf_slot_by_node_id,
          derive_selector_seed(task_seed)
      ),
      guided_iterate_count(guided_iterate_count_ref) {}

void guided_iterate_task::prepare_for_run(
    const std::vector<std::uint32_t>& newly_covered_leaf_ids,
    const std::vector<target_history_entry>& current_uncovered_histories
) {
    std::vector<head_changed_target> head_changed_targets;
    generate_evaluate_task_instance.consume_pending_top1_changes(head_changed_targets);
    if (!head_changed_targets.empty()) {
        decision_selector_instance.apply_top1_changes(head_changed_targets);
    }

    decision_selector_instance.refresh_from_history(current_uncovered_histories);
    decision_selector_instance.rebuild_heap(newly_covered_leaf_ids);
}

void guided_iterate_task::commit_history_updates(std::vector<target_history_delta>& out_deltas) {
    decision_selector_instance.commit_history_updates(out_deltas);
}

void guided_iterate_task::enter_experiment_mode() {
    experiment_mode_entered = true;
}

guided_iterate_run_result guided_iterate_task::run(
    std::uint64_t time_limit_ns,
    bool& need_larger_base_slice
) {
    guided_iterate_run_result run_result {};
    std::vector<double> selected_input_buffer(optimizer_instance.load_parameter_count(), 0.0);
    const bool pure_random_selection = !experiment_mode_entered;

    while (run_result.elapsed_ns < time_limit_ns) {
        std::uint32_t target_id = 0;
        double current_score = 0.0;
        const bool popped = decision_selector_instance.select_target_input(
            generate_evaluate_task_instance,
            target_id,
            selected_input_buffer.data(),
            current_score,
            pure_random_selection
        );
        if (!popped) {
            run_result.end_reason = guided_iterate_run_end_reason::no_selectable_target;
            return run_result;
        }

        const optimization_result optimizer_result = optimizer_instance.run(
            target_id,
            selected_input_buffer.data()
        );

        decision_selector_instance.update_after_iteration(
            target_id,
            current_score > 0.0
                ? (current_score - optimizer_result.best_score) / current_score
                : -1.0,
            experiment_mode_entered && !optimizer_result.succeeded
        );

        run_result.elapsed_ns += optimizer_result.elapsed_ns;
        run_result.guided_iterate_count_delta += 1;
        guided_iterate_count += 1;
        if (optimizer_result.elapsed_ns > time_limit_ns) {
            need_larger_base_slice = true;
        }
    }

    return run_result;
}
