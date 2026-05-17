#include "task/guided_iterate/guided_iterate_task.h"

#include "instrumentation/instrumentation_state.h"
#include "task/generate_evaluate/generate_evaluate_task.h"

#include <vector>

guided_iterate_task::guided_iterate_task(
    generate_evaluate_task& generate_evaluate_task_ref,
    optimizer& optimizer_ref,
    std::uint64_t& guided_iterate_count_ref,
    std::uint64_t target_covered_node_count
)
    : generate_evaluate_task_instance(generate_evaluate_task_ref),
      optimizer_instance(optimizer_ref),
      decision_selector_instance(
          g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids,
          g_instrumentation_static.leaf_slot_by_node_id,
          g_instrumentation_static.leaf_node_ids
      ),
      guided_iterate_count(guided_iterate_count_ref),
      target_covered_node_count(target_covered_node_count) {}

void guided_iterate_task::prepare_for_run(
    const std::vector<std::uint32_t>& newly_covered_leaf_ids,
    const std::vector<target_history_entry>& current_uncovered_histories,
    const std::vector<selector_snapshot_entry>& selector_snapshot,
    bool refresh_history_base_before_run
) {
    std::vector<head_changed_target> head_changed_targets;
    generate_evaluate_task_instance.consume_pending_top1_changes(head_changed_targets);
    if (!head_changed_targets.empty()) {
        decision_selector_instance.apply_top1_changes(head_changed_targets);
    }

    if (refresh_history_base_before_run) {
        decision_selector_instance.refresh_from_history(current_uncovered_histories);
    } else {
        decision_selector_instance.restore_selector_snapshot(selector_snapshot);
    }

    decision_selector_instance.rebuild_heap(newly_covered_leaf_ids);
}

void guided_iterate_task::commit_history_updates(std::vector<target_history_delta>& out_deltas) {
    decision_selector_instance.commit_history_updates(out_deltas);
}

void guided_iterate_task::export_selector_snapshot(
    std::vector<selector_snapshot_entry>& out_snapshot
) const {
    decision_selector_instance.export_selector_snapshot(out_snapshot);
}

double guided_iterate_task::compute_comparison_value(
    const std::vector<selector_snapshot_entry>& selector_snapshot
) {
    return decision_selector_instance.compute_comparison_value(selector_snapshot);
}

guided_iterate_run_result guided_iterate_task::run(
    std::uint64_t time_limit_ns,
    std::uint64_t sync_segment_ns,
    const std::function<void()>& sync_mid_run,
    std::vector<std::uint64_t>& round_best_target_count_by_slot,
    const std::vector<std::uint32_t>& round_newly_covered_leaf_ids
) {
    guided_iterate_run_result run_result {};
    std::vector<double> selected_input_buffer(optimizer_instance.load_parameter_count(), 0.0);
    std::size_t handled_newly_covered_leaf_count = round_newly_covered_leaf_ids.size();
    std::size_t last_sync_segment_index = 0;

    while (run_result.elapsed_ns < time_limit_ns) {
        if (g_instrumentation_runtime.covered_node_count >= target_covered_node_count) {
            return run_result;
        }

        std::uint32_t target_id = 0;
        std::uint32_t optimal_target_id = 0;
        double current_score = 0.0;
        const bool popped = decision_selector_instance.select_target_input(
            generate_evaluate_task_instance,
            target_id,
            optimal_target_id,
            selected_input_buffer.data(),
            current_score
        );
        if (!popped) {
            run_result.no_selectable_target = true;
            return run_result;
        }

        const std::uint32_t optimal_target_slot =
            g_instrumentation_static.leaf_slot_by_node_id[optimal_target_id];
        round_best_target_count_by_slot[optimal_target_slot] += 1;

        const optimization_result optimizer_result = optimizer_instance.run(
            target_id,
            selected_input_buffer.data()
        );
        
        run_result.elapsed_ns += optimizer_result.elapsed_ns;
        run_result.guided_iterate_count_delta += 1;
        guided_iterate_count += 1;

        const std::size_t current_sync_segment_index = static_cast<std::size_t>(run_result.elapsed_ns / sync_segment_ns);
        if (current_sync_segment_index > last_sync_segment_index) {
            sync_mid_run();
            last_sync_segment_index = current_sync_segment_index;
        }

        if (round_newly_covered_leaf_ids.size() > handled_newly_covered_leaf_count) {
            decision_selector_instance.remove_newly_covered_targets(
                round_newly_covered_leaf_ids,
                handled_newly_covered_leaf_count
            );
            handled_newly_covered_leaf_count = round_newly_covered_leaf_ids.size();
        }

        const double effective_best_score =
            optimizer_result.best_score < 0.0 || optimizer_result.best_score > current_score
                ? current_score
                : optimizer_result.best_score;
        decision_selector_instance.update_after_iteration(
            target_id,
            current_score > 0.0
                ? (current_score - effective_best_score) / current_score
                : -1.0
        );

        if (optimizer_result.elapsed_ns > local_max_optimizer_elapsed_ns) {
            local_max_optimizer_elapsed_ns = optimizer_result.elapsed_ns;
            run_result.next_round_base_slice_unit_update_requested = true;
            run_result.requested_next_round_base_slice_unit_ns =
                local_max_optimizer_elapsed_ns;
        }
    }

    return run_result;
}
