#pragma once

#include "instrumentation/instrumentation_state.h"
#include "shared/shared_state.h"
#include "task/generate_evaluate/initial_input_priority.h"

#include <cstdint>
#include <random>
#include <vector>

class generate_evaluate_task;

class decision_selector {
public:
    decision_selector(
        shared_state& shared_ref,
        const instrumentation_static_state& instrumentation_static_ref,
        instrumentation_runtime_state& instrumentation_runtime_ref,
        generate_evaluate_task& generate_evaluate_task_ref,
        std::uint64_t seed
    );

    bool select_target_input(
        std::uint32_t& target_id,
        double* output_input_buffer,
        double& output_score
    );
    void update_top1_batch(const std::vector<head_changed_target>& head_changed_targets);
    void update_after_iteration(
        std::uint32_t target_id,
        double progress_ratio,
        bool count_failure
    );
    void update_covered_targets();
    void refresh_from_history(const std::vector<target_history_entry>& history_entries);
    void commit_history_updates();

private:
    struct target_data {
        std::uint32_t target_id = k_invalid_node_id;
        std::uint32_t condition_count = 0;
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

    void update_top1(
        std::uint32_t target_id,
        const double* input_values,
        double top1_score
    );
    double compute_priority_value(const target_data& data) const;

    void rebuild_heap();

    void update_heap_for_target_slot(std::uint32_t target_slot);
    void remove_target_slot_from_heap(std::uint32_t target_slot);
    void insert_target_slot_into_heap(std::uint32_t target_slot);
    void sift_up(std::uint32_t heap_position);
    void sift_down(std::uint32_t heap_position);
    void swap_heap_positions(std::uint32_t left_position, std::uint32_t right_position);

    shared_state& shared;
    const instrumentation_static_state& instrumentation_static;
    instrumentation_runtime_state& instrumentation_runtime;
    generate_evaluate_task& generate_evaluate_task_instance;
    std::mt19937_64 engine;
    std::uint64_t last_seen_runtime_uncovered_target_count = 0;

    std::vector<target_data> target_data_by_slot;

    std::vector<heap_entry> priority_heap;
    std::vector<std::uint32_t> heap_position_by_target_slot;
};
