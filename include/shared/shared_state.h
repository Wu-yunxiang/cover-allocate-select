#pragma once

#include <atomic>
#include <cstdint>
#include <pthread.h>

struct allocation_plan {
    std::uint16_t slices[3] {0, 0, 0};
};

struct target_history_entry {
    double best_progress_ratio_sum = 0.0;
    std::uint64_t sample_count = 0;
    std::uint64_t failure_count = 0;
};

struct shared_state {
    std::atomic<bool> shutdown {false};
    std::atomic<bool> experiment_mode_enabled {false};
    std::atomic<std::uint64_t> base_slice_unit_ns {0};

    pthread_rwlock_t plan_lock {};
    allocation_plan current_plan {};
    std::uint64_t plan_version = 0;

    pthread_rwlock_t coverage_lock {};
    std::uint64_t last_new_coverage_time_ns = 0;
    // 位置信息
    std::uint64_t covered_all_offset = 0;
    std::uint64_t covered_all_count = 0;
    std::uint64_t covered_leaf_order_offset = 0;
    std::uint64_t covered_leaf_count = 0;

    pthread_rwlock_t target_history_lock {};
    // 位置信息
    std::uint64_t target_history_offset = 0;
    std::uint64_t target_history_entry_count = 0;
};

/*
Shared memory layout:

1. shared_state
2. covered_all_bits                               // starts at covered_all_offset, total storage size is rounded up by byte
3. covered_leaf_order[covered_leaf_count]         // starts at covered_leaf_order_offset
4. target_history[target_history_entry_count]     // starts at target_history_offset

All *_offset fields are byte offsets relative to the start address of the shared memory block.
*/
