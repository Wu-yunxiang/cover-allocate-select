#pragma once

#include "process/components/input_generator.h"
#include "process/components/optimizer.h"

#include <cstdint>
#include <random>
#include <vector>

struct self_iterate_run_result {
    std::uint64_t elapsed_ns = 0;
    std::uint64_t self_iterate_count_delta = 0;
};

class self_iterate_task {
public:
    self_iterate_task(
        input_generator& generator_ref,
        optimizer& optimizer_ref,
        const std::vector<std::uint32_t>& current_uncovered_leaf_ids_ref,
        std::uint64_t seed,
        std::uint64_t& self_iterate_count_ref
    );

    self_iterate_run_result run(std::uint64_t time_limit_ns, bool& need_larger_base_slice);

private:
    input_generator& generator;
    optimizer& optimizer_instance;
    const std::vector<std::uint32_t>& current_uncovered_leaf_ids;
    std::mt19937_64 engine;
    std::uint64_t& self_iterate_count;
};
