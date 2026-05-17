#pragma once

#include "process/components/process_output_buffer.h"

#include <cstddef>
#include <cstdint>
#include <random>

struct optimization_result {
    std::uint64_t elapsed_ns = 0;
    bool succeeded = false;
    double best_score = -1.0;
};

class optimizer {
public:
    explicit optimizer(
        std::size_t parameter_count_in,
        process_output_buffer& output_buffer_ref
    );

    optimization_result run(
        std::uint32_t target_id,
        const double* input_values
    );

    std::size_t load_parameter_count() const {
        return parameter_count;
    }

private:
    std::size_t parameter_count = 0;
    process_output_buffer& output_buffer;
    std::mt19937_64 engine;
    bool engine_initialized = false;
};
