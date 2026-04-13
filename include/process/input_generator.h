#pragma once

#include <cstddef>
#include <cstdint>

class input_generator {
public:
    explicit input_generator(std::uint64_t seed);

    void next_input(double* input_buffer, std::size_t input_count);
};
