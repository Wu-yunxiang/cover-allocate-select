#include "task/generate_evaluate/initial_input_priority.h"

#include "task/generate_evaluate/generate_evaluate_constants.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <utility>

shared_initial_input_storage::shared_initial_input_storage(std::size_t parameter_count_in)
    : parameter_count(parameter_count_in) {
    input_reference_counts.reserve(k_generate_collection_limit);
    input_values_storage.reserve(static_cast<std::size_t>(k_generate_collection_limit) * parameter_count);
}

std::uint32_t shared_initial_input_storage::allocate_input_slot() {
    if (!free_input_slots.empty()) {
        current_input_slot = free_input_slots.back();
        free_input_slots.pop_back();
        return current_input_slot;
    }

    current_input_slot = static_cast<std::uint32_t>(input_reference_counts.size());
    input_reference_counts.push_back(0);
    input_values_storage.resize((static_cast<std::size_t>(current_input_slot) + 1) * parameter_count);
    return current_input_slot;
}

single_target_initial_input_priority::single_target_initial_input_priority(
    shared_initial_input_storage& shared_input_storage_ref
)
    : shared_input_storage(shared_input_storage_ref) {
    heap.reserve(k_generate_collection_limit);
}

void single_target_initial_input_priority::push(double score) {
    initial_input_candidate candidate;
    candidate.score = score;
    candidate.input_slot = shared_input_storage.current_input_slot;
    heap.push_back(candidate);
    shared_input_storage.input_reference_counts[candidate.input_slot] += 1;
    sift_up(heap.size() - 1);
}

const initial_input_candidate& single_target_initial_input_priority::peek_best() const {
    assert(!heap.empty());
    return heap.front();
}

initial_input_candidate single_target_initial_input_priority::pop_best() {
    assert(!heap.empty());

    const initial_input_candidate best = heap.front();
    if (heap.size() == 1) {
        heap.pop_back();
    } else {
        heap.front() = heap.back();
        heap.pop_back();
        sift_down(0);
    }

    decrement_ref_count(best.input_slot);
    return best;
}

std::size_t single_target_initial_input_priority::size() const {
    return heap.size();
}

void single_target_initial_input_priority::clear() {
    for (const initial_input_candidate& candidate : heap) {
        decrement_ref_count(candidate.input_slot);
    }
    heap.clear();
}

void single_target_initial_input_priority::compact_by_threshold(double threshold) {
    const initial_input_candidate best_candidate = heap.front();
    std::size_t write_index = 0;
    for (std::size_t read_index = 0; read_index < heap.size(); ++read_index) {
        if (heap[read_index].score <= threshold) {
            if (write_index != read_index) {
                heap[write_index] = heap[read_index];
            }
            write_index += 1;
            continue;
        }

        decrement_ref_count(heap[read_index].input_slot);
    }

    if (write_index == 0) {
        heap[0] = best_candidate;
        write_index = 1;
    }

    heap.resize(write_index);
    heapify();
}

void single_target_initial_input_priority::shrink_to_size(std::size_t target_size) {
    while (heap.size() > target_size) {
        const initial_input_candidate removed_candidate = heap.back();
        heap.pop_back();
        decrement_ref_count(removed_candidate.input_slot);
    }
}

std::size_t single_target_initial_input_priority::copy_all_scores(double* output_score_buffer) const {
    for (std::size_t score_index = 0; score_index < heap.size(); ++score_index) {
        output_score_buffer[score_index] = heap[score_index].score;
    }
    return heap.size();
}

void single_target_initial_input_priority::decrement_ref_count(std::uint32_t input_slot) {
    shared_input_storage.input_reference_counts[input_slot] -= 1;
    if (shared_input_storage.input_reference_counts[input_slot] == 0) {
        shared_input_storage.free_input_slots.push_back(input_slot);
    }
}

void single_target_initial_input_priority::sift_up(std::size_t index) {
    while (index > 0) {
        const std::size_t parent_index = (index - 1) / 2;
        if (heap[parent_index].score <= heap[index].score) {
            return;
        }

        std::swap(heap[parent_index], heap[index]);
        index = parent_index;
    }
}

void single_target_initial_input_priority::sift_down(std::size_t index) {
    while (true) {
        const std::size_t left_child = index * 2 + 1;
        const std::size_t right_child = left_child + 1;
        std::size_t smallest = index;

        if (left_child < heap.size() && heap[left_child].score < heap[smallest].score) {
            smallest = left_child;
        }
        if (right_child < heap.size() && heap[right_child].score < heap[smallest].score) {
            smallest = right_child;
        }
        if (smallest == index) {
            return;
        }

        std::swap(heap[index], heap[smallest]);
        index = smallest;
    }
}

void single_target_initial_input_priority::heapify() {
    if (heap.size() <= 1) {
        return;
    }

    for (std::size_t index = heap.size() / 2; index > 0; --index) {
        sift_down(index - 1);
    }
}

initial_input_priorities::initial_input_priorities(
    std::size_t parameter_count,
    std::uint32_t target_count,
    const std::vector<std::uint32_t>& target_slot_by_target_id_ref,
    const std::vector<std::uint32_t>& current_uncovered_target_ids_ref
)
    : shared_input_storage(parameter_count),
      target_slot_by_target_id(target_slot_by_target_id_ref),
      current_uncovered_target_ids(current_uncovered_target_ids_ref),
      priorities_by_target_slot(),
      target_thresholds_by_slot(target_count, k_invalid_threshold),
      pending_top1_changes(),
      pending_top1_change_index_by_target_slot(target_count, k_invalid_pending_top1_change_slot) {
    priorities_by_target_slot.reserve(target_count);
    for (std::uint32_t target_slot = 0; target_slot < target_count; ++target_slot) {
        priorities_by_target_slot.emplace_back(shared_input_storage);
    }
    pending_top1_changes.reserve(target_count);
}

double* initial_input_priorities::allocate_next_input_buffer() {
    const std::uint32_t input_slot = shared_input_storage.allocate_input_slot();
    return shared_input_storage.input_values_storage.data() +
           static_cast<std::size_t>(input_slot) * shared_input_storage.parameter_count;
}

void initial_input_priorities::push(
    const std::vector<std::uint32_t>& scored_target_ids,
    const std::vector<double>& scores
) {
    assert(scored_target_ids.size() == scores.size());

    for (std::size_t index = 0; index < scored_target_ids.size(); ++index) {
        const std::uint32_t target_id = scored_target_ids[index];
        const std::uint32_t target_slot = target_slot_by_target_id[target_id];

        if (scores[index] <= target_thresholds_by_slot[target_slot]) {
            single_target_initial_input_priority& priority = priorities_by_target_slot[target_slot];
            const bool had_head_before = priority.size() != 0;
            initial_input_candidate old_head {};
            if (had_head_before) {
                old_head = priority.peek_best();
            }

            priority.push(scores[index]);

            const initial_input_candidate& new_head = priority.peek_best();
            if (!had_head_before || new_head.input_slot != old_head.input_slot ||
                new_head.score != old_head.score) {
                set_pending_top1_change(
                    target_id,
                    new_head.score,
                    new_head.input_slot
                );
            }
        }
    }

    if (shared_input_storage.input_reference_counts[shared_input_storage.current_input_slot] == 0) {
        shared_input_storage.free_input_slots.push_back(shared_input_storage.current_input_slot);
    }
}

void initial_input_priorities::consume_pending_top1_changes(
    std::vector<head_changed_target>& out_changes
) {
    out_changes.clear();
    out_changes.reserve(pending_top1_changes.size());

    for (const pending_head_changed_target& pending_top1_change : pending_top1_changes) {
        out_changes.push_back(
            head_changed_target {
                pending_top1_change.target_id,
                pending_top1_change.top1_score,
                pending_top1_change.input_slot == k_invalid_pending_top1_change_slot
                    ? nullptr
                    : shared_input_storage.input_values_storage.data() +
                          static_cast<std::size_t>(pending_top1_change.input_slot) *
                              shared_input_storage.parameter_count
            }
        );
        pending_top1_change_index_by_target_slot[
            target_slot_by_target_id[pending_top1_change.target_id]
        ] = k_invalid_pending_top1_change_slot;
    }
    pending_top1_changes.clear();
}

bool initial_input_priorities::pop_best_input(
    std::uint32_t target_id,
    double* output_input_buffer,
    double* output_score
) {
    const std::uint32_t target_slot = target_slot_by_target_id[target_id];

    single_target_initial_input_priority& priority = priorities_by_target_slot[target_slot];
    if (priority.size() == 0) {
        return false;
    }

    const initial_input_candidate best_candidate = priority.pop_best();
    const double* stored_input_values =
        shared_input_storage.input_values_storage.data() +
        static_cast<std::size_t>(best_candidate.input_slot) * shared_input_storage.parameter_count;
    std::copy_n(stored_input_values, shared_input_storage.parameter_count, output_input_buffer);
    if (output_score != nullptr) {
        *output_score = best_candidate.score;
    }
    return true;
}

bool initial_input_priorities::peek_best_input(
    std::uint32_t target_id,
    const double*& output_input_values,
    double* output_score
) const {
    const std::uint32_t target_slot = target_slot_by_target_id[target_id];

    const single_target_initial_input_priority& priority = priorities_by_target_slot[target_slot];
    if (priority.size() == 0) {
        output_input_values = nullptr;
        if (output_score != nullptr) {
            *output_score = 0.0;
        }
        return false;
    }

    const initial_input_candidate& best_candidate = priority.peek_best();
    output_input_values =
        shared_input_storage.input_values_storage.data() +
        static_cast<std::size_t>(best_candidate.input_slot) * shared_input_storage.parameter_count;
    if (output_score != nullptr) {
        *output_score = best_candidate.score;
    }
    return true;
}

void initial_input_priorities::update_uncovered_target_thresholds(
    const std::vector<double>& target_thresholds_by_slot_values
) {
    assert(target_thresholds_by_slot_values.size() == target_thresholds_by_slot.size());

    for (std::uint32_t target_id : current_uncovered_target_ids) {
        const std::uint32_t target_slot = target_slot_by_target_id[target_id];
        target_thresholds_by_slot[target_slot] = target_thresholds_by_slot_values[target_slot];
    }
}

void initial_input_priorities::compact_uncovered_targets_by_thresholds() {
    for (std::uint32_t target_id : current_uncovered_target_ids) {
        const std::uint32_t target_slot = target_slot_by_target_id[target_id];
        single_target_initial_input_priority& priority = priorities_by_target_slot[target_slot];
        priority.compact_by_threshold(target_thresholds_by_slot[target_slot]);
    }
    collection_phase_completed = true;
}

void initial_input_priorities::shrink_uncovered_target_queues_after_collection_if_needed() {
    if (!collection_phase_completed) {
        return;
    }

    const std::size_t capacity_limit =
        static_cast<std::size_t>(k_generate_capacity_limit_after_collection);
    const std::size_t shrink_target_size = capacity_limit / 2;
    for (std::uint32_t target_id : current_uncovered_target_ids) {
        const std::uint32_t target_slot = target_slot_by_target_id[target_id];
        single_target_initial_input_priority& priority = priorities_by_target_slot[target_slot];
        if (priority.size() > capacity_limit) {
            priority.shrink_to_size(shrink_target_size);
        }
    }
}

void initial_input_priorities::copy_uncovered_target_scores(
    const std::vector<double*>& output_score_buffers_for_uncovered_targets,
    std::vector<std::size_t>& copied_score_counts
) const {
    assert(current_uncovered_target_ids.size() == output_score_buffers_for_uncovered_targets.size());

    copied_score_counts.clear();
    copied_score_counts.reserve(current_uncovered_target_ids.size());

    for (std::size_t index = 0; index < current_uncovered_target_ids.size(); ++index) {
        const std::uint32_t target_id = current_uncovered_target_ids[index];
        const std::uint32_t target_slot = target_slot_by_target_id[target_id];

        copied_score_counts.push_back(
            priorities_by_target_slot[target_slot].copy_all_scores(
                output_score_buffers_for_uncovered_targets[index]
            )
        );
    }
}

void initial_input_priorities::update_covered_targets(
    const std::vector<std::uint32_t>& newly_covered_target_ids
) {
    for (std::uint32_t target_id : newly_covered_target_ids) {
        const std::uint32_t target_slot = target_slot_by_target_id[target_id];
        priorities_by_target_slot[target_slot].clear();
    }
}

void initial_input_priorities::set_pending_top1_change(
    std::uint32_t target_id,
    double top1_score,
    std::uint32_t input_slot
) {
    const std::uint32_t target_slot = target_slot_by_target_id[target_id];
    const std::uint32_t pending_index = pending_top1_change_index_by_target_slot[target_slot];
    if (pending_index == k_invalid_pending_top1_change_slot) {
        pending_top1_change_index_by_target_slot[target_slot] =
            static_cast<std::uint32_t>(pending_top1_changes.size());
        pending_top1_changes.push_back(
            pending_head_changed_target {
                target_id,
                top1_score,
                input_slot
            }
        );
        return;
    }

    pending_top1_changes[pending_index] = pending_head_changed_target {
        target_id,
        top1_score,
        input_slot
    };
}
