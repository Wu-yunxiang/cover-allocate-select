#pragma once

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
    optimizer(
        void (*function_under_cover_entry_ref)(const double* input_values),
        std::size_t parameter_count_in
    );

    optimization_result run(
        std::uint32_t target_id,
        const double* input_values
    );

    std::size_t load_parameter_count() const {
        return parameter_count;
    }

private:
    void (*function_under_cover_entry)(const double* input_values) = nullptr;
    std::size_t parameter_count = 0;
    std::mt19937_64 engine;
    bool engine_initialized = false;
};
