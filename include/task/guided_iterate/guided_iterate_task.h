#pragma once

#include "instrumentation/instrumentation_state.h"
#include "process/components/optimizer/optimizer.h"
#include "task/guided_iterate/decision_selector.h"

#include <cstdint>
#include <vector>
#include <functional>

class generate_evaluate_task;

struct guided_iterate_run_result {
    bool no_selectable_target = false;
    bool next_round_base_slice_unit_update_requested = false;
    std::uint64_t elapsed_ns = 0;
    std::uint64_t guided_iterate_count_delta = 0;
    std::uint64_t requested_next_round_base_slice_unit_ns = 0;
};

class guided_iterate_task {
public:
    guided_iterate_task(
        generate_evaluate_task& generate_evaluate_task_ref,
        optimizer& optimizer_ref,
        std::uint64_t& guided_iterate_count_ref,
        std::uint64_t target_covered_node_count
    );

    void prepare_for_run(
        const std::vector<std::uint32_t>& newly_covered_leaf_ids,
        const std::vector<target_history_entry>& current_uncovered_histories,
        const std::vector<selector_snapshot_entry>& selector_snapshot,
        bool refresh_history_base_before_run
    );
    void commit_history_updates(std::vector<target_history_delta>& out_deltas);
    void export_selector_snapshot(std::vector<selector_snapshot_entry>& out_snapshot) const;
    double compute_comparison_value(
        const std::vector<selector_snapshot_entry>& selector_snapshot
    );
    guided_iterate_run_result run(
        std::uint64_t time_limit_ns,
        std::uint64_t sync_segment_ns,
        const std::function<void()>& sync_mid_run,
        std::vector<std::uint64_t>& round_best_target_count_by_slot,
        const std::vector<std::uint32_t>& round_newly_covered_leaf_ids
    );

private:
    generate_evaluate_task& generate_evaluate_task_instance;
    optimizer& optimizer_instance;
    decision_selector decision_selector_instance;
    std::uint64_t& guided_iterate_count;
    std::uint64_t local_max_optimizer_elapsed_ns = 0;
    std::uint64_t target_covered_node_count = 0;
};
