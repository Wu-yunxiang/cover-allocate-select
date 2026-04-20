#include "process/components/input_generator.h"

input_generator::input_generator(std::uint64_t seed, std::size_t parameter_count_in)
    : parameter_count(parameter_count_in),
      engine(seed) {}

void input_generator::next_input(double* input_buffer) {
    for (std::size_t index = 0; index < parameter_count; ++index) {
        input_buffer[index] = distribution(engine);
    }
}
