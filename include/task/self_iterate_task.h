#pragma once

#include "process/components/input_generator.h"

#include <cstdint>

class self_iterate_task {
public:
    explicit self_iterate_task(input_generator& generator_ref);

    void run(std::uint64_t time_limit_ns);

private:
    input_generator& generator;
};
