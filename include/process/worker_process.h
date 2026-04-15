#pragma once

#include "process/process_base.h"

#include "shared/generate_evaluate_shared_state.h"

class worker_process : public process_base {
public:
    explicit worker_process(
        shared_state& shared_state_ref,
        generate_evaluate_shared_state& shared_generate_state_ref,
        std::uint64_t generator_seed,
        std::uint32_t process_id
    )
        : process_base(shared_state_ref, shared_generate_state_ref, generator_seed, process_id) {}

    void process() override;
};
