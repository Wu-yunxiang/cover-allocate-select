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
    void next_float64_batch(double* output_buffer, std::size_t size);
    double next_float64();
    static std::uint64_t double_to_bits(double value);
    static double bits_to_double(std::uint64_t bits);

    std::size_t parameter_count;
    std::mt19937_64 engine;
    std::vector<double> float_pool;
    std::size_t float_pool_index = 0;
    std::uint16_t current_bucket_ = 4;
};
