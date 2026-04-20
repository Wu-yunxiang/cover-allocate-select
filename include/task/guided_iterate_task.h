#pragma once

#include "process/components/decision_selector.h"
#include "process/components/optimizer.h"
#include "shared/shared_state.h"

#include <cstddef>
#include <cstdint>
#include <vector>

struct guided_iterate_run_result {
    std::uint64_t guided_iterate_count_delta = 0;
    bool need_larger_base_slice = false;
};

class guided_iterate_task {
public:
    guided_iterate_task(
        shared_state& shared_ref,
        optimizer& optimizer_ref,
        decision_selector& decision_selector_ref,
        std::size_t parameter_count
    );

    guided_iterate_run_result run(std::uint64_t time_limit_ns);

private:
    shared_state& shared;
    optimizer& optimizer_instance;
    decision_selector& decision_selector_instance;
    std::vector<double> selected_input_buffer;
};
