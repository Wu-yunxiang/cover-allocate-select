#pragma once

#include "task/generate_evaluate_task.h"

class guided_iterate_task {
public:
    explicit guided_iterate_task(generate_evaluate_task& generate_task_ref);

    void run(const task_context& context, task_result& result);

private:
    generate_evaluate_task& generate_task;
};
