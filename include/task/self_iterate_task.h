#pragma once

#include "process/input_generator.h"
#include "task/task_common.h"

class self_iterate_task {
public:
    explicit self_iterate_task(input_generator& generator_ref);

    void run(const task_context& context, task_result& result);

private:
    input_generator& generator;
};
