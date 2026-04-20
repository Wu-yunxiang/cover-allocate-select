#pragma once

#include "task/generate_evaluate/generate_evaluate_constants.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <pthread.h>
#include <vector>

struct generate_evaluate_shared_state {
    static generate_evaluate_shared_state* create_shared_mapping(
        std::uint32_t process_count,
        std::uint32_t leaf_count
    );

    void destroy_shared_mapping();

    void write_score(
        std::uint32_t process_id,
        std::uint32_t leaf_slot,
        std::uint16_t score_index,
        double score
    );
    void write_remaining_scores(
        std::uint32_t process_id,
        std::uint32_t leaf_slot,
        std::uint16_t begin_score_index,
        const double* score_buffer,
        std::uint16_t score_count
    );
    void finish_collection_and_sort(
        std::uint32_t process_id,
        std::uint16_t local_valid_score_count,
        const std::vector<std::uint32_t>& leaf_slots_to_sort
    );
    double query_threshold_by_percentile(std::uint32_t leaf_slot, double percentile) const;

    std::atomic<bool> collection_stop_requested {false};
    std::uint32_t collection_finished_process_count = 0;
    std::uint32_t sorted_process_count = 0;

    std::uint32_t total_process_count = 0;
    std::uint32_t leaf_count = 0;
    std::uint32_t valid_score_count_per_target = 0;
    std::uint32_t selected_sort_leaf_slot_count = 0;
    std::uint64_t mapping_size_bytes = 0;

    pthread_mutex_t phase_mutex {};
    pthread_cond_t phase_condition {};

    double* target_score_storage = nullptr;
    std::uint32_t* selected_sort_leaf_slots = nullptr;
};
