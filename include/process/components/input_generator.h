#pragma once

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

class input_generator {
public:
    explicit input_generator(std::uint64_t seed, std::size_t parameter_count);

    void next_input(double* input_buffer);

private:
    void refill_pool();
    void sample_float64_batch(double* output_buffer, std::size_t size);
    double sample_float64_value();
    std::uint64_t sample_sparse_mantissa();
    std::uint64_t sample_nan_payload();
    static double bits_to_double(std::uint64_t bits);

    std::size_t parameter_count;
    std::mt19937_64 engine;
    std::uniform_real_distribution<double> unit_distribution {0.0, 1.0};
    std::vector<double> float_pool;
    std::size_t float_pool_index = 0;
};
