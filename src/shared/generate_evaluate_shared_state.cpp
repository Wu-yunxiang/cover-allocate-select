#include "shared/generate_evaluate_shared_state.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <new>
#include <sys/mman.h>

namespace {

std::size_t align_offset(std::size_t offset, std::size_t alignment) {
    const std::size_t remainder = offset % alignment;
    if (remainder == 0) {
        return offset;
    }
    return offset + alignment - remainder;
}

std::size_t mapping_size_for(std::uint32_t process_count, std::uint32_t leaf_count) {
    std::size_t offset = sizeof(generate_evaluate_shared_state);

    offset = align_offset(offset, alignof(double));
    offset += sizeof(double) *
              static_cast<std::size_t>(process_count) *
              static_cast<std::size_t>(leaf_count) *
              static_cast<std::size_t>(k_generate_collection_limit);

    offset = align_offset(offset, alignof(std::uint32_t));
    offset += sizeof(std::uint32_t) * static_cast<std::size_t>(leaf_count);

    return offset;
}

}  // namespace

generate_evaluate_shared_state* generate_evaluate_shared_state::create_shared_mapping(
    std::uint32_t process_count,
    std::uint32_t leaf_count
) {
    const std::size_t mapping_size = mapping_size_for(process_count, leaf_count);
    void* mapping = mmap(nullptr, mapping_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    generate_evaluate_shared_state* state = new (mapping) generate_evaluate_shared_state();

    state->total_process_count = process_count;
    state->leaf_count = leaf_count;
    state->mapping_size_bytes = static_cast<std::uint64_t>(mapping_size);

    char* base = reinterpret_cast<char*>(state);
    std::size_t offset = sizeof(generate_evaluate_shared_state);

    offset = align_offset(offset, alignof(double));
    state->target_score_storage = reinterpret_cast<double*>(base + offset);
    offset += sizeof(double) *
              static_cast<std::size_t>(process_count) *
              static_cast<std::size_t>(leaf_count) *
              static_cast<std::size_t>(k_generate_collection_limit);

    offset = align_offset(offset, alignof(std::uint32_t));
    state->selected_sort_leaf_slots = reinterpret_cast<std::uint32_t*>(base + offset);

    pthread_mutexattr_t mutex_attributes;
    pthread_mutexattr_init(&mutex_attributes);
    pthread_mutexattr_setpshared(&mutex_attributes, PTHREAD_PROCESS_SHARED);
    pthread_mutex_init(&state->phase_mutex, &mutex_attributes);
    pthread_mutexattr_destroy(&mutex_attributes);

    pthread_condattr_t condition_attributes;
    pthread_condattr_init(&condition_attributes);
    pthread_condattr_setpshared(&condition_attributes, PTHREAD_PROCESS_SHARED);
    pthread_cond_init(&state->phase_condition, &condition_attributes);
    pthread_condattr_destroy(&condition_attributes);

    std::fill(
        state->target_score_storage,
        state->target_score_storage +
            static_cast<std::ptrdiff_t>(static_cast<std::size_t>(process_count) *
                                        static_cast<std::size_t>(leaf_count) *
                                        static_cast<std::size_t>(k_generate_collection_limit)),
        k_padding_score
    );
    std::fill(
        state->selected_sort_leaf_slots,
        state->selected_sort_leaf_slots + static_cast<std::ptrdiff_t>(leaf_count),
        0U
    );

    return state;
}

void generate_evaluate_shared_state::destroy_shared_mapping() {
    if (mapping_size_bytes != 0) {
        munmap(this, static_cast<std::size_t>(mapping_size_bytes));
    }
}

void generate_evaluate_shared_state::write_score(
    std::uint32_t process_id,
    std::uint32_t leaf_slot,
    std::uint16_t score_index,
    double score
) {
    assert(score_index < k_generate_collection_limit);

    const std::size_t target_offset =
        (static_cast<std::size_t>(leaf_slot) * static_cast<std::size_t>(total_process_count) +
         static_cast<std::size_t>(process_id)) *
            static_cast<std::size_t>(k_generate_collection_limit) +
        score_index;
    target_score_storage[target_offset] = score;
}

void generate_evaluate_shared_state::write_remaining_scores(
    std::uint32_t process_id,
    std::uint32_t leaf_slot,
    std::uint16_t begin_score_index,
    const double* score_buffer,
    std::uint16_t score_count
) {
    if (score_count == 0) {
        return;
    }

    assert(static_cast<std::uint32_t>(begin_score_index) + score_count <= k_generate_collection_limit);

    const std::size_t target_offset =
        (static_cast<std::size_t>(leaf_slot) * static_cast<std::size_t>(total_process_count) +
         static_cast<std::size_t>(process_id)) *
            static_cast<std::size_t>(k_generate_collection_limit) +
        begin_score_index;
    std::copy_n(score_buffer, score_count, target_score_storage + target_offset);
}

void generate_evaluate_shared_state::finish_collection_and_sort(
    std::uint32_t process_id,
    std::uint16_t local_valid_score_count,
    const std::vector<std::uint32_t>& leaf_slots_to_sort
) {
    collection_stop_requested.store(true, std::memory_order_release);

    pthread_mutex_lock(&phase_mutex);
    if (leaf_slots_to_sort.size() > static_cast<std::size_t>(selected_sort_leaf_slot_count)) {
        selected_sort_leaf_slot_count = static_cast<std::uint32_t>(leaf_slots_to_sort.size());
        if (!leaf_slots_to_sort.empty()) {
            std::copy(
                leaf_slots_to_sort.begin(),
                leaf_slots_to_sort.end(),
                selected_sort_leaf_slots
            );
        }
    }
    valid_score_count_per_target += local_valid_score_count;
    collection_finished_process_count += 1;
    pthread_cond_broadcast(&phase_condition);
    while (collection_finished_process_count < total_process_count) {
        pthread_cond_wait(&phase_condition, &phase_mutex);
    }
    pthread_mutex_unlock(&phase_mutex);

    const std::uint32_t slot_count_to_sort = selected_sort_leaf_slot_count;
    const std::uint32_t base_task_size = slot_count_to_sort / total_process_count;
    const std::uint32_t larger_task_count = slot_count_to_sort % total_process_count;
    const std::uint32_t begin_index =
        process_id * base_task_size + std::min(process_id, larger_task_count);
    const std::uint32_t end_index =
        begin_index + base_task_size + (process_id < larger_task_count ? 1U : 0U);
    const std::size_t target_score_capacity =
        static_cast<std::size_t>(total_process_count) * static_cast<std::size_t>(k_generate_collection_limit);
    for (std::uint32_t index = begin_index; index < end_index; ++index) {
        const std::uint32_t leaf_slot = selected_sort_leaf_slots[index];
        double* target_score_begin =
            target_score_storage + static_cast<std::size_t>(leaf_slot) * target_score_capacity;
        std::sort(target_score_begin, target_score_begin + static_cast<std::ptrdiff_t>(target_score_capacity));
    }

    pthread_mutex_lock(&phase_mutex);
    sorted_process_count += 1;
    pthread_cond_broadcast(&phase_condition);
    while (sorted_process_count < total_process_count) {
        pthread_cond_wait(&phase_condition, &phase_mutex);
    }
    pthread_mutex_unlock(&phase_mutex);
}

double generate_evaluate_shared_state::query_threshold_by_percentile(
    std::uint32_t leaf_slot,
    double percentile
) const {
    if (valid_score_count_per_target == 0) {
        return k_invalid_threshold;
    }

    const double clamped_percentile = std::clamp(percentile, 0.0, 1.0);
    const std::uint32_t rank = static_cast<std::uint32_t>(
        clamped_percentile * static_cast<double>(valid_score_count_per_target)
    );
    const std::uint32_t clamped_rank = std::min(rank, valid_score_count_per_target - 1);
    const std::size_t target_score_capacity =
        static_cast<std::size_t>(total_process_count) * static_cast<std::size_t>(k_generate_collection_limit);
    return target_score_storage[static_cast<std::size_t>(leaf_slot) * target_score_capacity + clamped_rank];
}
