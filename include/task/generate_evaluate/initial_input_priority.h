#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

struct shared_initial_input_storage {
    explicit shared_initial_input_storage(std::size_t parameter_count_in);

    std::uint32_t allocate_input_slot();

    std::vector<std::uint32_t> input_reference_counts;
    std::vector<double> input_values_storage;
    std::deque<std::uint32_t> free_input_slots;
    std::size_t parameter_count = 0;
    std::uint32_t current_input_slot = 0;
};

struct initial_input_candidate {
    double score = 0.0;
    std::uint32_t input_slot = 0;
};

struct head_changed_target {
    std::uint32_t target_id = 0;
    double top1_score = 0.0;
    const double* input_values = nullptr;
};

constexpr std::uint32_t k_invalid_pending_top1_change_slot = static_cast<std::uint32_t>(-1);

struct pending_head_changed_target {
    std::uint32_t target_id = 0;
    double top1_score = 0.0;
    std::uint32_t input_slot = k_invalid_pending_top1_change_slot;
};

class single_target_initial_input_priority {
public:
    explicit single_target_initial_input_priority(shared_initial_input_storage& shared_input_storage_ref);
    ~single_target_initial_input_priority();

    void push(double score);
    const initial_input_candidate& peek_best() const;
    initial_input_candidate pop_best();

    std::size_t size() const;

    void compact_by_threshold(double threshold);
    std::size_t copy_remaining_scores(double* output_score_buffer) const;

private:
    void decrement_ref_count(std::uint32_t input_slot);
    void sift_up(std::size_t index);
    void sift_down(std::size_t index);
    void heapify();

    std::vector<initial_input_candidate> heap;
    shared_initial_input_storage& shared_input_storage;
};

class initial_input_priorities {
public:
    initial_input_priorities(
        std::size_t parameter_count,
        std::uint32_t target_count,
        const std::vector<std::uint32_t>& target_slot_by_target_id_ref
    );

    double* allocate_next_input_buffer();
    void push(const std::vector<std::uint32_t>& uncovered_target_ids, const std::vector<double>& scores);
    void consume_pending_top1_changes(std::vector<head_changed_target>& out_changes);
    bool peek_best_input(
        std::uint32_t target_id,
        const double*& output_input_values,
        double* output_score
    ) const;
    bool pop_best_input(std::uint32_t target_id, double* output_input_buffer, double* output_score);
    void update_target_thresholds(
        const std::vector<std::uint32_t>& uncovered_target_ids,
        const std::vector<double>& thresholds_for_uncovered_targets
    );
    void compact_uncovered_targets_by_thresholds(
        const std::vector<std::uint32_t>& uncovered_target_ids,
        const std::vector<double>& thresholds_for_uncovered_targets
    );
    void copy_remaining_scores(
        const std::vector<std::uint32_t>& uncovered_target_ids,
        const std::vector<double*>& output_score_buffers_for_uncovered_targets,
        std::vector<std::size_t>& copied_score_counts
    ) const;
    void update_covered_targets(const std::vector<std::uint32_t>& newly_covered_target_ids);

private:
    void set_pending_top1_change(
        std::uint32_t target_id,
        double top1_score,
        std::uint32_t input_slot
    );

    shared_initial_input_storage shared_input_storage;
    const std::vector<std::uint32_t>& target_slot_by_target_id;
    std::vector<std::unique_ptr<single_target_initial_input_priority>> priorities_by_target_slot;
    std::vector<double> threshold_by_target_slot;
    std::vector<pending_head_changed_target> pending_top1_changes;
    std::vector<std::uint32_t> pending_top1_change_index_by_target_slot;
};
