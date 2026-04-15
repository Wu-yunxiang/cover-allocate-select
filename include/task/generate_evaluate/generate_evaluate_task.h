#pragma once

#include "instrumentation/instrumentation_state.h"
#include "process/input_generator.h"
#include "shared/generate_evaluate_shared_state.h"
#include "task/generate_evaluate/generate_evaluate_constants.h"
#include "task/generate_evaluate/initial_input_priority.h"

#include <cstddef>
#include <cstdint>
#include <vector>

enum class generate_run_end_reason {
    budget_exhausted,
    collection_stop,
};

struct generate_run_result {
    generate_run_end_reason end_reason = generate_run_end_reason::budget_exhausted;
    std::uint64_t generated_input_count_delta = 0;
    std::uint64_t elapsed_ns = k_invalid_elapsed_ns;
};

class generate_evaluate_task {
public:
    explicit generate_evaluate_task(
        input_generator& input_generator_ref,
        generate_evaluate_shared_state& shared_generate_state_ref,
        const instrumentation_static_state& instrumentation_static_ref,
        std::uint32_t process_id
    );

    generate_run_result run(std::uint64_t time_limit_ns, double threshold);
    bool pop_best_input(std::uint32_t leaf_id, double* output_input_buffer, double* output_score);
    void set_experiment_mode(bool enabled);

private:
    struct initial_input_subsystem {
        shared_initial_input_storage shared_input_storage;
        std::vector<single_target_initial_input_priority> priority_by_leaf_slot;
        std::vector<double> local_sample_score_storage;
        std::vector<std::uint16_t> local_sample_count_by_leaf_slot;
        std::vector<std::uint16_t> shared_written_score_count_by_leaf_slot;
        std::vector<double> generated_input_buffer;
    };

    std::size_t sample_offset(std::uint32_t leaf_slot, std::uint16_t sample_index) const;
    std::uint32_t leaf_slot_for_leaf_id(std::uint32_t leaf_id) const;

    void initialize_local_subsystem();
    void complete_collection_phase_once();
    bool should_stop_collection_before_generate() const;
    void apply_threshold_filter_if_needed(double threshold);
    void maybe_record_local_sample(std::uint32_t leaf_slot, double score);
    void publish_consumed_score(std::uint32_t leaf_slot, double score);
    std::uint16_t final_valid_score_count_for_active_targets() const;
    void publish_remaining_heap_scores();
    double compute_placeholder_score(std::uint32_t leaf_id, const double* input_values) const;

    input_generator& random_input_generator;
    generate_evaluate_shared_state& shared_generate_state;
    const instrumentation_static_state& instrumentation_static;

    initial_input_subsystem initial_inputs;

    bool collection_finished_local = false;
    bool collection_phase_completed = false;
    bool experiment_mode_enabled = false;
    bool threshold_filter_applied = false;
    std::uint64_t completed_generate_round_count = 0;
    std::uint64_t collected_input_generation_count = 0;
    std::uint32_t local_process_id = 0;
    double active_threshold = k_invalid_threshold;
};
