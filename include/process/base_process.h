#pragma once

#include "instrumentation/instrumentation_state.h"
#include "process/components/input_generator.h"
#include "process/components/optimizer.h"
#include "shared/generate_evaluate_shared_state.h"
#include "shared/shared_state.h"
#include "task/generate_evaluate/generate_evaluate_task.h"
#include "task/self_iterate_task.h"

#include <cstdint>

extern "C" void __function_under_cover_entry(const double* input_values);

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
          optimizer_instance(
              __function_under_cover_entry,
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
          self_iterate_task_runner(
              generator,
              optimizer_instance,
              g_instrumentation_runtime,
              generator_seed + 1,
              local_counters.self_iterate_count
          ) {}
    virtual ~base_process() = default;
    virtual void process() = 0;

protected:
    shared_state& shared;
    generate_evaluate_shared_state& shared_generate;

    local_task_counters local_counters;
    input_generator generator;
    optimizer optimizer_instance;
    generate_evaluate_task generate_evaluate_task_runner;
    self_iterate_task self_iterate_task_runner;
};
