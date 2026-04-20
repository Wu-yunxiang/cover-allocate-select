#pragma once

#include <cstddef>
#include <cstdint>
#include <random>

class input_generator {
public:
    explicit input_generator(std::uint64_t seed, std::size_t parameter_count);

    void next_input(double* input_buffer);

private:
    std::size_t parameter_count;
    std::mt19937_64 engine;
    std::uniform_real_distribution<double> distribution {-1.0, 1.0};
};
