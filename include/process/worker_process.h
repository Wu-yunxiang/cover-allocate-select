#pragma once

#include "process/process_base.h"

class worker_process : public process_base {
public:
    explicit worker_process(shared_state& shared_state_ref, std::uint64_t generator_seed)
        : process_base(shared_state_ref, generator_seed) {}

    void process() override;
};
