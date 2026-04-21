#pragma once

#include "instrumentation/instrumentation_state.h"
#include "process/components/coverage_feedback_sink.h"
#include "process/components/input_generator.h"
#include "shared/generate_evaluate_shared_state.h"
#include "task/generate_evaluate/initial_input_priority.h"

#include <cstddef>
#include <cstdint>
#include <vector>

enum class generate_run_end_reason {
    budget_exhausted,
    collection_transition_processed,
    first_run_collection_finished,
};

struct generate_run_request {
    std::uint64_t time_limit_ns;
    const std::vector<std::uint32_t>& uncovered_leaf_ids;
    const std::vector<double>& thresholds_for_uncovered_leaves;
};

struct generate_run_result {
    generate_run_end_reason end_reason = generate_run_end_reason::budget_exhausted;
    std::uint64_t elapsed_ns = 0;
    std::uint64_t generated_input_count_delta = 0;
};

class generate_evaluate_task {
public:
    generate_evaluate_task(
        generate_evaluate_shared_state& shared_generate_state_ref,
        const instrumentation_static_state& instrumentation_static_ref,
        instrumentation_runtime_state& instrumentation_runtime_ref,
        input_generator& input_generator_ref,
        coverage_feedback_sink& coverage_feedback_sink_ref,
        std::uint64_t& generated_count_ref,
        std::uint32_t process_id
    );

    generate_run_result run(
        const generate_run_request& request,
        bool& need_larger_base_slice
    );
    bool has_entered_run() const;
    bool collection_phase_completed() const;
    void update_covered_targets(const std::vector<std::uint32_t>& newly_covered_leaf_ids);
    void consume_pending_top1_changes(std::vector<head_changed_target>& out_changes);
    bool finalize_collection(
        const std::vector<std::uint32_t>& uncovered_leaf_ids,
        const std::vector<double>& thresholds_for_uncovered_leaves
    );
    bool pop_best_input(
        std::uint32_t uncovered_leaf_id,
        double* output_input_buffer,
        double& output_score,
        bool& has_next_top1,
        const double*& next_input_values,
        double& next_score
    );

private:
    void finalize_collection_phase(
        const std::vector<std::uint32_t>& uncovered_leaf_ids,
        const std::vector<double>& thresholds_for_uncovered_leaves
    );
    std::uint64_t run_input(const double* input_values);

    generate_evaluate_shared_state& shared_generate_state;
    const instrumentation_static_state& instrumentation_static;
    instrumentation_runtime_state& instrumentation_runtime;
    input_generator& input_generator_instance;
    coverage_feedback_sink& coverage_feedback_sink_instance;
    std::uint64_t& generated_count;

    initial_input_priorities initial_input_priority_state;
    std::vector<std::uint16_t> next_shared_score_index_by_leaf_slot;

    bool collection_phase_completed_flag = false;
    bool has_entered_run_flag = false;
    std::uint32_t local_process_id = 0;
};
