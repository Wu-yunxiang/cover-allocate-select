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

struct target_history_delta {
    std::uint32_t leaf_id = 0;
    double progress_ratio_sum_delta = 0.0;
    std::uint64_t sample_count_delta = 0;
    std::uint64_t failure_count_delta = 0;
};

struct shared_state {
    // 全局停机标志。true 表示所有进程应尽快结束运行。
    std::atomic<bool> shutdown {false};

    // 基础时间片单位，单位为纳秒。
    pthread_rwlock_t base_slice_unit_lock {};
    std::uint64_t base_slice_unit_ns = 0;
    bool base_slice_unit_never_updated = true;

    // 保护 current_plan 和 plan_version。
    pthread_rwlock_t plan_lock {};

    // 当前正式生效的三类任务时间片配比。
    allocation_plan current_plan {};

    // current_plan 的版本号。
    // 调用方应保存自己的本地版本号，并通过 refresh_plan_if_changed 判断是否需要刷新本地 plan。
    std::uint64_t plan_version = 0;

    // 保护覆盖相关共享状态及其尾部数组。
    pthread_rwlock_t coverage_lock {};

    // covered_all_bits 在整块共享内存中的起始字节偏移。
    // covered_all_bits 按字节打包保存所有需要覆盖目标的位状态：
    // bit 下标就是原节点编号，1 表示该目标已覆盖，0 表示未覆盖。
    std::uint64_t covered_all_offset = 0;

    // 当前 covered_all_bits 中被置为 1 的 bit 数量。
    std::uint64_t covered_all_count = 0;

    // covered_all_order 在整块共享内存中的起始字节偏移。
    // covered_all_order 只记录所有节点首次进入 shared covered_all_bits 的顺序，
    // 元素值使用原节点编号。
    std::uint64_t covered_all_order_offset = 0;

    // covered_leaf_order 在整块共享内存中的起始字节偏移。
    // covered_leaf_order 只记录叶节点的首次覆盖顺序，元素值使用原节点编号。
    std::uint64_t covered_leaf_order_offset = 0;

    // 当前 covered_leaf_order 已写入的有效元素个数。
    // 当前有效区间始终是 [0, covered_leaf_count)。
    std::uint64_t covered_leaf_count = 0;

    // 保护 target_history 尾部数组。
    pthread_rwlock_t target_history_lock {};

    // target_history 在整块共享内存中的起始字节偏移。
    std::uint64_t target_history_offset = 0;

    // target_history 数组长度。
    // 当前约定它等于 node_count，而不是 leaf_count。
    // 因此后续用原节点编号直接索引 target_history 是成立的。
    std::uint64_t target_history_entry_count = 0;

    // 创建并初始化一整块共享内存。
    // 当前约定：
    // total_all 传 node_count
    // total_leaf 传 leaf_count
    static shared_state* create_shared_mapping(std::uint64_t total_all, std::uint64_t total_leaf);

    // 释放当前共享内存映射。
    void destroy_shared_mapping();

    // 请求停机。
    void request_shutdown();

    // 读取停机标志。
    bool load_shutdown() const;

    // 如果 candidate_value 大于当前基础时间片或者该函数没被调用过，则进程安全地更新为该值。
    void update_base_slice_unit_ns(std::uint64_t candidate_value);

    // 读取基础时间片单位。
    std::uint64_t load_base_slice_unit_ns() const;

    // 若共享 plan 版本已变化，则在一次读锁内刷新 local_version 和 local_plan。
    bool refresh_plan_if_changed(std::uint64_t& local_version, allocation_plan& local_plan) const;

    // 发布新 plan，并返回更新后的版本号。
    std::uint64_t publish_plan(const allocation_plan& new_plan);

    // 按需读取 leaf_ids 对应的 target_history 项。
    // out_entries 的顺序与 leaf_ids 一一对应。
    void load_target_history(
        const std::vector<std::uint32_t>& leaf_ids,
        std::vector<target_history_entry>& out_entries
    ) const;

    void update_target_history_batch(const std::vector<target_history_delta>& deltas);

    // 读取当前 covered_leaf_order 的有效元素个数。
    std::uint64_t load_covered_leaf_count() const;

    // 一次读取 shared 中新增的节点覆盖与新增叶覆盖。
    // covered_all_order 与 covered_leaf_order 都只追加、不回写旧元素。
    void load_newly_covered_ids_since(
        std::uint64_t last_seen_covered_all_count,
        std::vector<std::uint32_t>& out_all_ids,
        std::uint64_t last_seen_covered_leaf_count,
        std::vector<std::uint32_t>& out_leaf_ids
    ) const;

    // 读取当前 covered_all_bits 中已覆盖目标数量。
    std::uint64_t load_covered_all_count() const;

    // 一次提交本轮新覆盖。
    // covered_all_ids 和 covered_leaf_ids 中的 id 都使用原节点编号。
    // 当前实现依赖 covered_leaf_ids 内部不重复，并且 leaf_id 与 covered_all_bits 使用同一套编号空间。
    std::uint32_t mark_covered_all_and_append_leaf(
        const std::vector<std::uint32_t>& covered_all_ids,
        const std::vector<std::uint32_t>& covered_leaf_ids
    );
};

/*
共享内存布局：

1. shared_state
2. covered_all_bits
   起点：covered_all_offset
   大小：按 total_all 个 bit 向上按字节取整
3. covered_all_order
   起点：covered_all_order_offset
   容量：按 total_all 个 std::uint32_t 分配
   当前有效区间：[0, covered_all_count)
4. covered_leaf_order
   起点：covered_leaf_order_offset
   容量：按 total_leaf 个 std::uint32_t 分配
   当前有效区间：[0, covered_leaf_count)
5. target_history
   起点：target_history_offset
   长度：target_history_entry_count

所有 *_offset 都是相对整块共享内存起始地址的字节偏移。
*/
