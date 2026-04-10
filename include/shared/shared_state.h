#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <pthread.h>
#include <vector>

struct allocation_plan {
    std::uint16_t slices[3] {0, 0, 0};
};

struct target_history_entry {
    double progress_ratio_sum = 0.0;
    std::uint64_t sample_count = 0;
    std::uint64_t failure_count = 0;
};

struct shared_state {
    // 1.成员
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

    // 2.方法
    static shared_state* create_shared_mapping(std::uint64_t total_all, std::uint64_t total_leaf);
    void destroy_shared_mapping();

    void request_shutdown();
    bool load_shutdown() const;

    bool try_enable_experiment_mode(std::uint64_t now_ns);
    bool load_experiment_mode_enabled() const;

    bool try_double_base_slice_unit_ns(std::uint64_t observed_value);
    std::uint64_t load_base_slice_unit_ns() const;

    bool refresh_plan_if_changed(std::uint64_t& local_version, allocation_plan& local_plan) const;
    std::uint64_t publish_plan(const allocation_plan& new_plan);

    void load_target_history(std::vector<target_history_entry>& out_entries) const;
    void update_target_history(
        const std::vector<std::uint32_t>& leaf_ids,
        double progress_ratio_sum_delta,
        std::uint64_t sample_count_delta,
        std::uint64_t failure_count_delta
    );

    std::uint64_t load_covered_leaf_count() const;
    void load_newly_covered_leaf_ids_since(
        std::uint64_t last_seen_count,
        std::vector<std::uint32_t>& out_leaf_ids
    ) const;

    std::uint64_t load_covered_all_count() const;
    bool mark_covered_all_and_append_leaf(
        const std::vector<std::uint32_t>& covered_all_ids,
        const std::vector<std::uint32_t>& covered_leaf_ids,
        std::uint64_t now_ns
    );
};

/*
Shared memory layout:

1. shared_state
2. covered_all_bits                               // starts at covered_all_offset, total storage size is rounded up by byte
3. covered_leaf_order[...]                        // starts at covered_leaf_order_offset, current valid range is [0, covered_leaf_count)
4. target_history[target_history_entry_count]     // starts at target_history_offset

All *_offset fields are byte offsets relative to the start address of the shared memory block.
*/
