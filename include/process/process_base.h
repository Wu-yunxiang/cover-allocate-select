#pragma once

#include "instrumentation/instrumentation_state.h"
#include "process/input_generator.h"
#include "shared/generate_evaluate_shared_state.h"
#include "shared/shared_state.h"
#include "task/generate_evaluate/generate_evaluate_task.h"
#include "task/guided_iterate_task.h"
#include "task/self_iterate_task.h"

#include <cstdint>

struct local_task_counters {
    std::uint64_t generated_count = 0;
    std::uint64_t guided_iterate_count = 0;
    std::uint64_t self_iterate_count = 0;
};

class process_base {
public:
    explicit process_base(
        shared_state& shared_state_ref,
        generate_evaluate_shared_state& shared_generate_state_ref,
        std::uint64_t generator_seed,
        std::uint32_t process_id
    )
        : shared(shared_state_ref),
          shared_generate(shared_generate_state_ref),
          generator(generator_seed),
          generate_evaluate_task_runner(generator, shared_generate_state_ref, g_instrumentation_static, process_id),
          guided_iterate_task_runner(generate_evaluate_task_runner),
          self_iterate_task_runner(generator),
          local_counters {} {}
    virtual ~process_base() = default;
    virtual void process() = 0;

protected:
    shared_state& shared;
    generate_evaluate_shared_state& shared_generate;

    input_generator generator;
    generate_evaluate_task generate_evaluate_task_runner;
    guided_iterate_task guided_iterate_task_runner;
    self_iterate_task self_iterate_task_runner;

    local_task_counters local_counters;
};
