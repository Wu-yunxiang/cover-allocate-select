#pragma once

#include "process/input_generator.h"
#include "task/task_common.h"

#include <cstddef>
#include <cstdint>
#include <queue>
#include <vector>

struct prioritized_initial_input {
    std::uint64_t initial_input_id = 0;
    std::vector<double> input_values;
    std::uint64_t satisfied_condition_count = 0;
    double last_unsatisfied_distance = 0.0;

    bool operator<(const prioritized_initial_input& other) const {
        if (satisfied_condition_count != other.satisfied_condition_count) {
            return satisfied_condition_count < other.satisfied_condition_count;
        }
        if (last_unsatisfied_distance != other.last_unsatisfied_distance) {
            return last_unsatisfied_distance > other.last_unsatisfied_distance;
        }
        return initial_input_id > other.initial_input_id;
    }
};

using initial_input_priority_queue = std::priority_queue<prioritized_initial_input>;

class generate_evaluate_task {
public:
    explicit generate_evaluate_task(input_generator& generator_ref);

    void run(std::uint64_t time_limit_ns, task_result& result);

    const prioritized_initial_input& top_initial_input(std::uint32_t uncovered_leaf_id) const;

private:
    input_generator& generator;
    std::vector<initial_input_priority_queue> initial_input_queues_by_leaf_id;
    std::size_t top_k = 0;
    std::uint64_t next_initial_input_id = 0;
};
