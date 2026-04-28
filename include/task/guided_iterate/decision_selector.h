#pragma once

#include "shared/shared_state.h"
#include "task/generate_evaluate/initial_input_priority.h"

#include <cstdint>
#include <random>
#include <vector>

class generate_evaluate_task;

struct selector_snapshot_entry {
    std::uint32_t target_id = 0;
    double progress_ratio_sum_base = 0.0;
    std::uint64_t sample_count_base = 0;
    std::uint64_t failure_count_base = 0;
};

class decision_selector {
public:
    decision_selector(
        const std::vector<std::uint32_t>& current_uncovered_leaf_ids_ref,
        const std::vector<std::uint32_t>& leaf_slot_by_node_id_ref,
        const std::vector<std::uint32_t>& leaf_node_ids_ref
    );

    bool select_target_input(
        generate_evaluate_task& generate_evaluate_task_instance,
        std::uint32_t& target_id,
        std::uint32_t& optimal_target_id,
        double* output_input_buffer,
        double& output_score,
        bool pure_random_selection
    );
    void apply_top1_changes(const std::vector<head_changed_target>& head_changed_targets);
    void update_after_iteration(
        std::uint32_t target_id,
        double progress_ratio,
        bool count_failure
    );
    void export_selector_snapshot(std::vector<selector_snapshot_entry>& out_snapshot) const;
    void restore_selector_snapshot(const std::vector<selector_snapshot_entry>& selector_snapshot);
    double compute_comparison_value(
        const std::vector<selector_snapshot_entry>& selector_snapshot
    );
    void remove_newly_covered_targets(
        const std::vector<std::uint32_t>& newly_covered_leaf_ids,
        std::size_t begin_index
    );
    void refresh_from_history(const std::vector<target_history_entry>& current_uncovered_histories);
    void rebuild_heap(const std::vector<std::uint32_t>& newly_covered_leaf_ids);
    void commit_history_updates(std::vector<target_history_delta>& out_deltas);

private:
    struct target_data {
        std::uint32_t target_id;
        double top1_score = 0.0;
        const double* initial_input_values = nullptr;
        double progress_ratio_sum_base = 0.0;
        std::uint64_t sample_count_base = 0;
        std::uint64_t failure_count_base = 0;
        double pending_progress_ratio_sum_delta = 0.0;
        std::uint64_t pending_sample_count_delta = 0;
        std::uint64_t pending_failure_count_delta = 0;
    };

    struct heap_entry {
        double priority_value = 0.0;
        target_data* data = nullptr;
    };

    double compute_priority_value(const target_data& data) const;

    void update_heap_for_target_slot(std::uint32_t target_slot);
    void remove_target_slot_from_heap(std::uint32_t target_slot);
    void insert_target_slot_into_heap(std::uint32_t target_slot);
    void sift_up(std::uint32_t heap_position);
    void sift_down(std::uint32_t heap_position);
    void swap_heap_positions(std::uint32_t left_position, std::uint32_t right_position);

    std::mt19937_64 engine;
    const std::vector<std::uint32_t>& current_uncovered_leaf_ids;
    const std::vector<std::uint32_t>& leaf_slot_by_node_id;

    std::vector<target_data> target_data_by_slot;

    std::vector<heap_entry> priority_heap;
    std::vector<std::uint32_t> heap_position_by_target_slot;
};
