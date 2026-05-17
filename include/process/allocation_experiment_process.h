#pragma once

#include "process/base_process/base_process.h"

#include "shared/generate_evaluate_shared_state.h"

class allocation_experiment_process : public base_process {
public:
    explicit allocation_experiment_process(
        shared_state& shared_state_ref,
        generate_evaluate_shared_state& shared_generate_state_ref,
        std::uint64_t process_seed,
        std::uint32_t process_id,
        std::uint64_t process_deadline_ns,
        std::uint64_t target_covered_node_count
    )
        : base_process(
              shared_state_ref,
              shared_generate_state_ref,
              process_seed,
              process_id,
              process_deadline_ns,
              target_covered_node_count
          ) {}

    bool process() override;
};
