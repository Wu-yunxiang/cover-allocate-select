#pragma once

#include "instrumentation/instrumentation_state.h"
#include "process/components/input_generator.h"
#include "shared/generate_evaluate_shared_state.h"
#include "shared/shared_state.h"
#include "task/generate_evaluate/generate_evaluate_task.h"
#include "task/self_iterate_task.h"

#include <cstdint>

struct local_task_counters {
    std::uint64_t generated_count = 0;
    std::uint64_t guided_iterate_count = 0;
    std::uint64_t self_iterate_count = 0;
};

class base_process {
public:
    explicit base_process(
        shared_state& shared_state_ref,
        generate_evaluate_shared_state& shared_generate_state_ref,
        std::uint64_t generator_seed,
        std::uint32_t process_id
    )
        : shared(shared_state_ref),
          shared_generate(shared_generate_state_ref),
          local_counters {},
          generator(
              generator_seed,
              static_cast<std::size_t>(g_instrumentation_static.parameter_count)
          ),
          generate_evaluate_task_runner(
              shared_state_ref,
              shared_generate_state_ref,
              g_instrumentation_static,
              g_instrumentation_runtime,
              generator,
              local_counters.generated_count,
              process_id
          ),
          self_iterate_task_runner(generator) {}
    virtual ~base_process() = default;
    virtual void process() = 0;

protected:
    shared_state& shared;
    generate_evaluate_shared_state& shared_generate;

    local_task_counters local_counters;
    input_generator generator;
    generate_evaluate_task generate_evaluate_task_runner;
    self_iterate_task self_iterate_task_runner;
};
