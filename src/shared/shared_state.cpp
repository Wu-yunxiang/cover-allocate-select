#include "shared/shared_state.h"

#include <cstring>
#include <new>
#include <sys/mman.h>

namespace {

constexpr std::uint64_t k_initial_base_slice_unit_ns = 100000;
constexpr std::uint16_t k_initial_generate_slices = 60;
constexpr std::uint16_t k_initial_guided_slices = 30;
constexpr std::uint16_t k_initial_random_slices = 10;
constexpr std::uint64_t k_round_slice_count = 100;

}

shared_state* shared_state::create_shared_mapping(std::uint64_t total_all, std::uint64_t total_leaf) {
    const std::size_t covered_all_bytes = static_cast<std::size_t>((total_all + 7) / 8);

    std::size_t offset = sizeof(shared_state);
    const std::uint64_t covered_all_offset = static_cast<std::uint64_t>(offset);

    offset += covered_all_bytes;
    {
        const std::size_t remainder = offset % alignof(std::uint32_t);
        if (remainder != 0) {
            offset += alignof(std::uint32_t) - remainder;
        }
    }
    const std::uint64_t covered_all_order_offset = static_cast<std::uint64_t>(offset);

    offset += sizeof(std::uint32_t) * static_cast<std::size_t>(total_all);
    {
        const std::size_t remainder = offset % alignof(std::uint32_t);
        if (remainder != 0) {
            offset += alignof(std::uint32_t) - remainder;
        }
    }
    const std::uint64_t covered_leaf_order_offset = static_cast<std::uint64_t>(offset);

    offset += sizeof(std::uint32_t) * static_cast<std::size_t>(total_leaf);
    {
        const std::size_t remainder = offset % alignof(target_history_entry);
        if (remainder != 0) {
            offset += alignof(target_history_entry) - remainder;
        }
    }
    const std::uint64_t target_history_offset = static_cast<std::uint64_t>(offset);

    offset += sizeof(target_history_entry) * static_cast<std::size_t>(total_all);

    void* mapping = mmap(nullptr, offset, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    shared_state* state = new (mapping) shared_state();

    state->shutdown.store(false, std::memory_order_release);
    state->base_slice_unit_ns = k_initial_base_slice_unit_ns;
    state->base_slice_unit_never_updated = true;

    state->current_plan.slices[0] = k_initial_generate_slices;
    state->current_plan.slices[1] = k_initial_guided_slices;
    state->current_plan.slices[2] = k_initial_random_slices;
    state->plan_version = 0;

    state->covered_all_offset = covered_all_offset;
    state->covered_all_count = 0;
    state->covered_all_order_offset = covered_all_order_offset;
    state->covered_leaf_order_offset = covered_leaf_order_offset;
    state->covered_leaf_count = 0;
    state->target_history_offset = target_history_offset;
    state->target_history_entry_count = total_all;

    pthread_rwlockattr_t attr;
    pthread_rwlockattr_init(&attr);
    pthread_rwlockattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
    pthread_rwlock_init(&state->base_slice_unit_lock, &attr);
    pthread_rwlock_init(&state->plan_lock, &attr);
    pthread_rwlock_init(&state->coverage_lock, &attr);
    pthread_rwlock_init(&state->target_history_lock, &attr);
    pthread_rwlockattr_destroy(&attr);

    std::uint8_t* covered_all_bytes_ptr =
        reinterpret_cast<std::uint8_t*>(reinterpret_cast<char*>(state) + state->covered_all_offset);
    std::uint32_t* covered_all_order_ptr =
        reinterpret_cast<std::uint32_t*>(reinterpret_cast<char*>(state) + state->covered_all_order_offset);
    std::uint32_t* covered_leaf_order_ptr =
        reinterpret_cast<std::uint32_t*>(reinterpret_cast<char*>(state) + state->covered_leaf_order_offset);
    target_history_entry* target_history_ptr =
        reinterpret_cast<target_history_entry*>(reinterpret_cast<char*>(state) + state->target_history_offset);

    std::memset(covered_all_bytes_ptr, 0, covered_all_bytes);
    std::memset(covered_all_order_ptr, 0, sizeof(std::uint32_t) * static_cast<std::size_t>(total_all));
    std::memset(covered_leaf_order_ptr, 0, sizeof(std::uint32_t) * static_cast<std::size_t>(total_leaf));
    for (std::uint64_t i = 0; i < total_all; ++i) {
        target_history_ptr[i] = target_history_entry {};
    }

    return state;
}

void shared_state::destroy_shared_mapping() {
    const std::size_t total_bytes =
        static_cast<std::size_t>(target_history_offset) +
        sizeof(target_history_entry) * static_cast<std::size_t>(target_history_entry_count);
    if (total_bytes != 0) {
        munmap(this, total_bytes);
    }
}

void shared_state::request_shutdown() {
    shutdown.store(true, std::memory_order_release);
}

bool shared_state::load_shutdown() const {
    return shutdown.load(std::memory_order_acquire);
}

void shared_state::update_base_slice_unit_ns(std::uint64_t candidate_value) {
    pthread_rwlock_wrlock(&base_slice_unit_lock);
    if (base_slice_unit_never_updated || base_slice_unit_ns < candidate_value) {
        base_slice_unit_ns = candidate_value;
        base_slice_unit_never_updated = false;
    }
    pthread_rwlock_unlock(&base_slice_unit_lock);
}

std::uint64_t shared_state::load_base_slice_unit_ns() const {
    pthread_rwlock_rdlock(const_cast<pthread_rwlock_t*>(&base_slice_unit_lock));
    const std::uint64_t value = base_slice_unit_ns;
    pthread_rwlock_unlock(const_cast<pthread_rwlock_t*>(&base_slice_unit_lock));
    return value;
}

bool shared_state::refresh_plan_if_changed(std::uint64_t& local_version, allocation_plan& local_plan) const {
    pthread_rwlock_rdlock(const_cast<pthread_rwlock_t*>(&plan_lock));

    if (local_version == plan_version) {
        pthread_rwlock_unlock(const_cast<pthread_rwlock_t*>(&plan_lock));
        return false;
    }

    local_plan = current_plan;
    local_version = plan_version;
    pthread_rwlock_unlock(const_cast<pthread_rwlock_t*>(&plan_lock));
    return true;
}

std::uint64_t shared_state::publish_plan(const allocation_plan& new_plan) {
    pthread_rwlock_wrlock(&plan_lock);

    current_plan = new_plan;
    plan_version += 1;
    const std::uint64_t version = plan_version;
    pthread_rwlock_unlock(&plan_lock);
    return version;
}

void shared_state::load_target_history(
    const std::vector<std::uint32_t>& leaf_ids,
    std::vector<target_history_entry>& out_entries
) const {
    out_entries.resize(leaf_ids.size());
    pthread_rwlock_rdlock(const_cast<pthread_rwlock_t*>(&target_history_lock));
    const target_history_entry* target_history_ptr =
        reinterpret_cast<const target_history_entry*>(reinterpret_cast<const char*>(this) + target_history_offset);
    for (std::size_t index = 0; index < leaf_ids.size(); ++index) {
        out_entries[index] = target_history_ptr[leaf_ids[index]];
    }
    pthread_rwlock_unlock(const_cast<pthread_rwlock_t*>(&target_history_lock));
}

void shared_state::update_target_history_batch(
    const std::vector<target_history_delta>& deltas
) {
    if (deltas.empty()) {
        return;
    }

    pthread_rwlock_wrlock(&target_history_lock);
    target_history_entry* target_history_ptr =
        reinterpret_cast<target_history_entry*>(reinterpret_cast<char*>(this) + target_history_offset);
    for (const target_history_delta& delta : deltas) {
        target_history_entry& entry = target_history_ptr[delta.leaf_id];
        entry.progress_ratio_sum += delta.progress_ratio_sum_delta;
        entry.sample_count += delta.sample_count_delta;
        entry.failure_count += delta.failure_count_delta;
    }
    pthread_rwlock_unlock(&target_history_lock);
}

std::uint64_t shared_state::load_covered_leaf_count() const {
    pthread_rwlock_rdlock(const_cast<pthread_rwlock_t*>(&coverage_lock));
    const std::uint64_t count = covered_leaf_count;
    pthread_rwlock_unlock(const_cast<pthread_rwlock_t*>(&coverage_lock));
    return count;
}

void shared_state::load_newly_covered_ids_since(
    std::uint64_t last_seen_covered_all_count,
    std::vector<std::uint32_t>& out_all_ids,
    std::uint64_t last_seen_covered_leaf_count,
    std::vector<std::uint32_t>& out_leaf_ids
) const {
    const std::uint32_t* covered_all_begin_ptr = nullptr;
    std::size_t covered_all_copy_count = 0;
    const std::uint32_t* covered_leaf_begin_ptr = nullptr;
    std::size_t covered_leaf_copy_count = 0;

    pthread_rwlock_rdlock(const_cast<pthread_rwlock_t*>(&coverage_lock));
    const std::uint32_t* covered_all_order_ptr =
        reinterpret_cast<const std::uint32_t*>(reinterpret_cast<const char*>(this) + covered_all_order_offset);
    const std::uint32_t* covered_leaf_order_ptr =
        reinterpret_cast<const std::uint32_t*>(reinterpret_cast<const char*>(this) + covered_leaf_order_offset);
    const std::uint64_t current_covered_all_count = covered_all_count;
    const std::uint64_t current_covered_leaf_count = covered_leaf_count;
    covered_all_begin_ptr = covered_all_order_ptr + last_seen_covered_all_count;
    covered_all_copy_count = static_cast<std::size_t>(
        current_covered_all_count - last_seen_covered_all_count
    );
    covered_leaf_begin_ptr = covered_leaf_order_ptr + last_seen_covered_leaf_count;
    covered_leaf_copy_count = static_cast<std::size_t>(
        current_covered_leaf_count - last_seen_covered_leaf_count
    );
    pthread_rwlock_unlock(const_cast<pthread_rwlock_t*>(&coverage_lock));

    // 两个顺序数组都只追加、不回写旧元素，所以在解锁后按当前区间复制是安全的。
    out_all_ids.assign(
        covered_all_begin_ptr,
        covered_all_begin_ptr + covered_all_copy_count
    );
    out_leaf_ids.assign(
        covered_leaf_begin_ptr,
        covered_leaf_begin_ptr + covered_leaf_copy_count
    );
}

std::uint64_t shared_state::load_covered_all_count() const {
    pthread_rwlock_rdlock(const_cast<pthread_rwlock_t*>(&coverage_lock));
    const std::uint64_t count = covered_all_count;
    pthread_rwlock_unlock(const_cast<pthread_rwlock_t*>(&coverage_lock));
    return count;
}

std::uint32_t shared_state::mark_covered_all_and_append_leaf(
    const std::vector<std::uint32_t>& covered_all_ids,
    const std::vector<std::uint32_t>& covered_leaf_ids
) {
    pthread_rwlock_wrlock(&coverage_lock);

    std::uint8_t* covered_all_bytes_ptr =
        reinterpret_cast<std::uint8_t*>(reinterpret_cast<char*>(this) + covered_all_offset);
    std::uint32_t* covered_all_order_ptr =
        reinterpret_cast<std::uint32_t*>(reinterpret_cast<char*>(this) + covered_all_order_offset);
    std::uint32_t* covered_leaf_order_ptr =
        reinterpret_cast<std::uint32_t*>(reinterpret_cast<char*>(this) + covered_leaf_order_offset);

    for (std::uint32_t leaf_id : covered_leaf_ids) {
        const std::size_t bit_index = static_cast<std::size_t>(leaf_id);
        const std::size_t byte_index = static_cast<std::size_t>(bit_index / 8);
        const std::uint8_t bit_mask = static_cast<std::uint8_t>(1u << (bit_index % 8));
        if ((covered_all_bytes_ptr[byte_index] & bit_mask) != 0) {
            continue;
        }

        covered_leaf_order_ptr[covered_leaf_count] = leaf_id;
        covered_leaf_count += 1;
    }

    std::uint32_t new_global_covered_count = 0;

    for (std::uint32_t covered_all_id : covered_all_ids) {
        const std::size_t bit_index = static_cast<std::size_t>(covered_all_id);
        const std::size_t byte_index = static_cast<std::size_t>(bit_index / 8);
        const std::uint8_t bit_mask = static_cast<std::uint8_t>(1u << (bit_index % 8));
        if ((covered_all_bytes_ptr[byte_index] & bit_mask) != 0) {
            continue;
        }

        covered_all_bytes_ptr[byte_index] |= bit_mask;
        covered_all_order_ptr[covered_all_count] = covered_all_id;
        covered_all_count += 1;
        new_global_covered_count += 1;
    }

    pthread_rwlock_unlock(&coverage_lock);
    return new_global_covered_count;
}
