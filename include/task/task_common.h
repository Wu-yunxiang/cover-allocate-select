#pragma once

#include "instrumentation/instrumentation_state.h"
#include "shared/shared_state.h"

#include <cstdint>
#include <vector>

struct task_context {
    const instrumentation_static_state& static_state;
    instrumentation_runtime_state& runtime_state;
    const std::vector<target_history_entry>& target_history_snapshot;
    std::uint64_t budget_ns = 0;
    bool experiment_mode_enabled = false;
};

struct task_result {
    std::vector<std::uint32_t> covered_all_ids;
    std::vector<std::uint32_t> covered_leaf_ids;
    std::vector<std::uint32_t> target_history_leaf_ids;
    double progress_ratio_sum_delta = 0.0;
    std::uint64_t sample_count_delta = 0;
    std::uint64_t failure_count_delta = 0;
    std::uint64_t executed_count = 0;
    std::uint64_t elapsed_ns = 0;
    bool observed_slice_too_small = false;

    void clear() {
        covered_all_ids.clear();
        covered_leaf_ids.clear();
        target_history_leaf_ids.clear();
        progress_ratio_sum_delta = 0.0;
        sample_count_delta = 0;
        failure_count_delta = 0;
        executed_count = 0;
        elapsed_ns = 0;
        observed_slice_too_small = false;
    }
};
