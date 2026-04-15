#include "process/input_generator.h"

input_generator::input_generator(std::uint64_t seed)
    : engine(seed) {}

void input_generator::next_input(double* input_buffer, std::size_t input_count) {
    for (std::size_t index = 0; index < input_count; ++index) {
        input_buffer[index] = distribution(engine);
    }
}
