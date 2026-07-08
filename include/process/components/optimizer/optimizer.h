#pragma once

#include "process/components/process_output_buffer.h"

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

struct optimization_result {
    std::uint64_t elapsed_ns = 0;
    bool succeeded = false;
    double best_score = -1.0;
};

class optimizer {
public:
    explicit optimizer(
        std::size_t parameter_count_in,
        process_output_buffer& output_buffer_ref,
        std::uint64_t process_deadline_ns
    );

    optimization_result run(
        std::uint32_t target_id,
        const double* input_values
    );

    std::size_t load_parameter_count() const {
        return parameter_count;
    }

private:
    struct sample_evaluation_result {
        double score = 0.0;
        bool target_covered = false;
        bool has_new_coverage = false;
        bool all_covered = false;
        std::uint32_t depth_gap = 0;
        double raw_distance = 0.0;
    };

    sample_evaluation_result evaluate_target_sample(
        std::uint32_t target_leaf_id,
        const std::vector<double>& candidate_input,
        std::uint64_t& coverage_update_elapsed_ns,
        std::size_t objective_call_count
    );

    std::size_t parameter_count = 0;
    process_output_buffer& output_buffer;
    std::uint64_t process_deadline_ns = 0;
    std::mt19937_64 engine;
    bool engine_initialized = false;
};
