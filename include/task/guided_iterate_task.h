#pragma once

#include "task/generate_evaluate/generate_evaluate_task.h"

#include <cstdint>

class guided_iterate_task {
public:
    explicit guided_iterate_task(generate_evaluate_task& generate_task_ref);

    void run(std::uint64_t time_limit_ns);

private:
    generate_evaluate_task& generate_task;
};
