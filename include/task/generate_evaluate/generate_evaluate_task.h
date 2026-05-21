#pragma once

#include "instrumentation/instrumentation_state.h"
#include "process/components/coverage_updater.h"
#include "process/components/input_generator.h"
#include "process/components/process_output_buffer.h"
#include "shared/generate_evaluate_shared_state.h"
#include "task/generate_evaluate/initial_input_priority.h"

#include <cstddef>
#include <cstdint>
#include <vector>
#include <functional>

enum class collection_phase_state {
    collecting_shared_scores,
    shared_collection_finished_pending_rebuild,
    collection_ready,
};

struct generate_run_result {
    bool collection_finished_this_round = false;
    std::uint64_t elapsed_ns = 0;
    std::uint64_t generated_input_count_delta = 0;
};

class generate_evaluate_task {
public:
    generate_evaluate_task(
        generate_evaluate_shared_state& shared_generate_state_ref,
        input_generator& input_generator_ref,
        std::uint64_t& generated_count_ref,
        std::uint32_t process_id,
        std::uint64_t process_deadline_ns,
        std::uint64_t target_covered_node_count,
        process_output_buffer& output_buffer_ref
    );

    generate_run_result run(
        std::uint64_t time_limit_ns,
        std::uint64_t sync_segment_ns,
        const std::function<void()>& sync_mid_run
    );
    collection_phase_state load_collection_phase_state() const;
    bool collection_phase_completed() const;
    void finish_shared_collection_if_collecting();
    void update_uncovered_target_thresholds(const std::vector<double>& leaf_thresholds_by_slot);
    void rebuild_collection_by_thresholds(const std::vector<double>& leaf_thresholds_by_slot);
    void update_covered_targets(const std::vector<std::uint32_t>& newly_covered_leaf_ids);
    void consume_pending_top1_changes(std::vector<head_changed_target>& out_changes);
    bool pop_best_input(
        std::uint32_t uncovered_leaf_id,
        double* output_input_buffer,
        double& output_score,
        bool& has_next_top1,
        const double*& next_input_values,
        double& next_score
    );

private:
    std::uint64_t run_input(const double* input_values);

    generate_evaluate_shared_state& shared_generate_state;
    input_generator& input_generator_instance;
    std::uint64_t& generated_count;

    initial_input_priorities initial_input_priority_state;
    std::vector<std::uint16_t> next_shared_score_index_by_leaf_slot;

    collection_phase_state collection_state = collection_phase_state::collecting_shared_scores;
    std::uint32_t local_process_id = 0;
    std::uint64_t process_deadline_ns = 0;
    std::uint64_t target_covered_node_count = 0;
    process_output_buffer& output_buffer;
};
