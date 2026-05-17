#pragma once

#include "process/components/input_generator.h"
#include "process/components/optimizer/optimizer.h"

#include <cstdint>
#include <random>
#include <vector>
#include <functional>

struct self_iterate_run_result {
    std::uint64_t elapsed_ns = 0;
    std::uint64_t self_iterate_count_delta = 0;
};

class self_iterate_task {
public:
    self_iterate_task(
        input_generator& generator_ref,
        optimizer& optimizer_ref,
        std::uint64_t& self_iterate_count_ref,
        std::uint64_t target_covered_node_count
    );

    self_iterate_run_result run(
        std::uint64_t time_limit_ns,
        std::uint64_t sync_segment_ns,
        const std::function<void()>& sync_mid_run
    );

private:
    input_generator& generator;
    optimizer& optimizer_instance;
    const std::vector<std::uint32_t>& current_uncovered_leaf_ids;
    std::mt19937_64 engine;
    std::uint64_t& self_iterate_count;
    std::uint64_t target_covered_node_count = 0;
};
