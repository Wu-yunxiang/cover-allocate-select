#include "task/guided_iterate/decision_selector.h"

#include "task/generate_evaluate/generate_evaluate_task.h"
#include "utils/seed_generator.h"

#include <algorithm>
#include <cassert>
#include <limits>

namespace {

constexpr std::uint32_t k_invalid_heap_position = static_cast<std::uint32_t>(-1);

}

decision_selector::decision_selector(
    const std::vector<std::uint32_t>& current_uncovered_leaf_ids_ref,
    const std::vector<std::uint32_t>& leaf_slot_by_node_id_ref,
    const std::vector<std::uint32_t>& leaf_node_ids_ref
)
    : engine(g_seed_generator->next_seed()),
      current_uncovered_leaf_ids(current_uncovered_leaf_ids_ref),
      leaf_slot_by_node_id(leaf_slot_by_node_id_ref),
      target_data_by_slot(leaf_node_ids_ref.size()),
      heap_position_by_target_slot(
          leaf_node_ids_ref.size(),
          k_invalid_heap_position
      ) {
    for (std::uint32_t target_slot = 0;
         target_slot < static_cast<std::uint32_t>(leaf_node_ids_ref.size());
         ++target_slot) {
        target_data& data = target_data_by_slot[target_slot];
        data.target_id = leaf_node_ids_ref[target_slot];
    }
}

bool decision_selector::select_target_input(
    generate_evaluate_task& generate_evaluate_task_instance,
    std::uint32_t& target_id,
    std::uint32_t& optimal_target_id,
    double* output_input_buffer,
    double& output_score,
    bool pure_random_selection
) {
    if (!pure_random_selection) {
        if(priority_heap.empty()){
            return false;
        }
        optimal_target_id = priority_heap.front().data->target_id;
    }

    if (pure_random_selection || (engine() & 1ULL) == 0) {
        if (current_uncovered_leaf_ids.empty()) {
            return false;
        }

        std::uniform_int_distribution<std::size_t> distribution(
            0,
            current_uncovered_leaf_ids.size() - 1
        );
        target_id = current_uncovered_leaf_ids[distribution(engine)];
    } else {
        target_id = optimal_target_id;
    }

    bool has_next_top1 = false;
    const double* next_input_values = nullptr;
    double next_score = 0.0;
    if (!generate_evaluate_task_instance.pop_best_input(
            target_id,
            output_input_buffer,
            output_score,
            has_next_top1,
            next_input_values,
            next_score
        )) {
        return false;
    }

    const std::uint32_t target_slot = leaf_slot_by_node_id[target_id];

    target_data& data = target_data_by_slot[target_slot];
    if (has_next_top1) {
        data.initial_input_values = next_input_values;
        data.top1_score = next_score;
        update_heap_for_target_slot(target_slot);
    } else {
        data.initial_input_values = nullptr;
        data.top1_score = 0.0;
        remove_target_slot_from_heap(target_slot);
    }
    return true;
}

void decision_selector::apply_top1_changes(
    const std::vector<head_changed_target>& head_changed_targets
) {
    for (const head_changed_target& head_changed_target : head_changed_targets) {
        const std::uint32_t target_slot = leaf_slot_by_node_id[head_changed_target.target_id];
        target_data& data = target_data_by_slot[target_slot];
        data.initial_input_values = head_changed_target.input_values;
        data.top1_score = head_changed_target.top1_score;
    }
}

void decision_selector::update_after_iteration(
    std::uint32_t target_id,
    double progress_ratio,
    bool count_failure
) {
    const std::uint32_t target_slot = leaf_slot_by_node_id[target_id];

    target_data& data = target_data_by_slot[target_slot];
    if (progress_ratio != -1.0) {
        data.pending_progress_ratio_sum_delta += progress_ratio;
        data.pending_sample_count_delta += 1;
    }
    if (count_failure) {
        data.pending_failure_count_delta += 1;
    }

    if (data.initial_input_values == nullptr) {
        return;
    }

    update_heap_for_target_slot(target_slot);
}

void decision_selector::export_selector_snapshot(
    std::vector<selector_snapshot_entry>& out_snapshot
) const {
    assert(out_snapshot.size() == target_data_by_slot.size());

    for (const std::uint32_t target_id : current_uncovered_leaf_ids) {
        const std::uint32_t target_slot = leaf_slot_by_node_id[target_id];
        const target_data& data = target_data_by_slot[target_slot];
        out_snapshot[target_slot] = selector_snapshot_entry {
            data.target_id,
            data.progress_ratio_sum_base,
            data.sample_count_base,
            data.failure_count_base
        };
    }
}

void decision_selector::restore_selector_snapshot(
    const std::vector<selector_snapshot_entry>& selector_snapshot
) {
    assert(selector_snapshot.size() == target_data_by_slot.size());

    for (const std::uint32_t target_id : current_uncovered_leaf_ids) {
        const std::uint32_t target_slot = leaf_slot_by_node_id[target_id];
        const selector_snapshot_entry& snapshot_entry = selector_snapshot[target_slot];
        target_data& data = target_data_by_slot[target_slot];
        data.progress_ratio_sum_base = snapshot_entry.progress_ratio_sum_base;
        data.sample_count_base = snapshot_entry.sample_count_base;
        data.failure_count_base = snapshot_entry.failure_count_base;
        data.pending_progress_ratio_sum_delta = 0.0;
        data.pending_sample_count_delta = 0;
        data.pending_failure_count_delta = 0;
    }
}

double decision_selector::compute_comparison_value(
    const std::vector<selector_snapshot_entry>& selector_snapshot
) {
    assert(selector_snapshot.size() == target_data_by_slot.size());

    double comparison_value = -1.0;
    for (std::size_t index = 0; index < current_uncovered_leaf_ids.size(); ++index) {
        const std::uint32_t target_slot = leaf_slot_by_node_id[current_uncovered_leaf_ids[index]];
        target_data& data = target_data_by_slot[target_slot];
        const double failure_count_base = data.failure_count_base;
        data.failure_count_base = selector_snapshot[target_slot].failure_count_base;
        comparison_value = std::max(comparison_value, compute_priority_value(data));
        data.failure_count_base = failure_count_base;
    }
    return comparison_value;
}

void decision_selector::remove_newly_covered_targets(
    const std::vector<std::uint32_t>& newly_covered_leaf_ids,
    std::size_t begin_index
) {
    for (std::size_t index = begin_index; index < newly_covered_leaf_ids.size(); ++index) {
        const std::uint32_t target_id = newly_covered_leaf_ids[index];
        const std::uint32_t target_slot = leaf_slot_by_node_id[target_id];
        target_data& data = target_data_by_slot[target_slot];
        data.initial_input_values = nullptr;
        data.top1_score = 0.0;
        remove_target_slot_from_heap(target_slot);
    }
}

void decision_selector::refresh_from_history(
    const std::vector<target_history_entry>& current_uncovered_histories
) {
    assert(current_uncovered_leaf_ids.size() == current_uncovered_histories.size());
    for (std::size_t index = 0; index < current_uncovered_leaf_ids.size(); ++index) {
        const std::uint32_t target_slot = leaf_slot_by_node_id[current_uncovered_leaf_ids[index]];
        target_data& data = target_data_by_slot[target_slot];
        const target_history_entry& history_entry = current_uncovered_histories[index];
        data.progress_ratio_sum_base = history_entry.progress_ratio_sum;
        data.sample_count_base = history_entry.sample_count;
        data.failure_count_base = history_entry.failure_count;
        data.pending_progress_ratio_sum_delta = 0.0;
        data.pending_sample_count_delta = 0;
        data.pending_failure_count_delta = 0;
    }
}

void decision_selector::commit_history_updates(std::vector<target_history_delta>& out_deltas) {
    out_deltas.clear();
    out_deltas.reserve(current_uncovered_leaf_ids.size());

    for (std::uint32_t target_id : current_uncovered_leaf_ids) {
        target_data& data = target_data_by_slot[leaf_slot_by_node_id[target_id]];
        if (data.pending_progress_ratio_sum_delta == 0.0 &&
            data.pending_sample_count_delta == 0 &&
            data.pending_failure_count_delta == 0) {
            continue;
        }

        out_deltas.push_back(
            target_history_delta {
                data.target_id,
                data.pending_progress_ratio_sum_delta,
                data.pending_sample_count_delta,
                data.pending_failure_count_delta
            }
        );
    }
}

double decision_selector::compute_priority_value(const target_data& data) const {
    if (data.initial_input_values == nullptr) {
        return 0.0;
    }

    if (data.top1_score <= 0.0) {
        return std::numeric_limits<double>::infinity();
    }

    const std::uint64_t sample_count =
        data.sample_count_base + data.pending_sample_count_delta;
    if (sample_count == 0) {
        return 0.0;
    }

    const double progress_ratio =
        (data.progress_ratio_sum_base + data.pending_progress_ratio_sum_delta) /
        static_cast<double>(sample_count);
    if (progress_ratio >= 1.0) {
        return std::numeric_limits<double>::infinity();
    }
    if (progress_ratio <= 0.0) {
        return 0.0;
    }

    const double failure_count = static_cast<double>(
        data.failure_count_base + data.pending_failure_count_delta
    );
    const double failure_square = failure_count * failure_count;
    return progress_ratio / (1.0 - progress_ratio) / data.top1_score /
           (failure_square * failure_square + 1.0);
}

void decision_selector::rebuild_heap(
    const std::vector<std::uint32_t>& newly_covered_leaf_ids
) {
    for (std::uint32_t target_id : newly_covered_leaf_ids) {
        const std::uint32_t target_slot = leaf_slot_by_node_id[target_id];
        target_data& data = target_data_by_slot[target_slot];
        data.initial_input_values = nullptr;
        data.top1_score = 0.0;
        remove_target_slot_from_heap(target_slot);
    }

    for (std::uint32_t target_id : current_uncovered_leaf_ids) {
        const std::uint32_t target_slot = leaf_slot_by_node_id[target_id];
        const target_data& data = target_data_by_slot[target_slot];
        if (data.initial_input_values == nullptr) {
            remove_target_slot_from_heap(target_slot);
            continue;
        }

        if (heap_position_by_target_slot[target_slot] == k_invalid_heap_position) {
            insert_target_slot_into_heap(target_slot);
            continue;
        }

        update_heap_for_target_slot(target_slot);
    }
}

void decision_selector::update_heap_for_target_slot(std::uint32_t target_slot) {
    const std::uint32_t heap_position = heap_position_by_target_slot[target_slot];
    priority_heap[heap_position].priority_value =
        compute_priority_value(target_data_by_slot[target_slot]);
    sift_up(heap_position);
    sift_down(heap_position);
}

void decision_selector::remove_target_slot_from_heap(std::uint32_t target_slot) {
    const std::uint32_t heap_position = heap_position_by_target_slot[target_slot];
    if (heap_position == k_invalid_heap_position) {
        return;
    }

    heap_position_by_target_slot[target_slot] = k_invalid_heap_position;
    if (heap_position == priority_heap.size() - 1) {
        priority_heap.pop_back();
        return;
    }

    priority_heap[heap_position] = priority_heap.back();
    priority_heap.pop_back();
    const std::uint32_t moved_target_slot =
        leaf_slot_by_node_id[priority_heap[heap_position].data->target_id];
    heap_position_by_target_slot[moved_target_slot] = heap_position;
    sift_up(heap_position);
    sift_down(heap_position);
}

void decision_selector::insert_target_slot_into_heap(std::uint32_t target_slot) {
    heap_position_by_target_slot[target_slot] = static_cast<std::uint32_t>(priority_heap.size());
    priority_heap.push_back(
        heap_entry {
            compute_priority_value(target_data_by_slot[target_slot]),
            &target_data_by_slot[target_slot]
        }
    );
    sift_up(static_cast<std::uint32_t>(priority_heap.size() - 1));
}

void decision_selector::sift_up(std::uint32_t heap_position) {
    while (heap_position > 0) {
        const std::uint32_t parent_position = (heap_position - 1) / 2;
        if (priority_heap[parent_position].priority_value >=
            priority_heap[heap_position].priority_value) {
            return;
        }

        swap_heap_positions(parent_position, heap_position);
        heap_position = parent_position;
    }
}

void decision_selector::sift_down(std::uint32_t heap_position) {
    while (true) {
        const std::uint32_t left_child_position = heap_position * 2 + 1;
        const std::uint32_t right_child_position = left_child_position + 1;
        std::uint32_t best_position = heap_position;

        if (left_child_position < priority_heap.size() &&
            priority_heap[left_child_position].priority_value >
                priority_heap[best_position].priority_value) {
            best_position = left_child_position;
        }
        if (right_child_position < priority_heap.size() &&
            priority_heap[right_child_position].priority_value >
                priority_heap[best_position].priority_value) {
            best_position = right_child_position;
        }
        if (best_position == heap_position) {
            return;
        }

        swap_heap_positions(heap_position, best_position);
        heap_position = best_position;
    }
}

void decision_selector::swap_heap_positions(
    std::uint32_t left_position,
    std::uint32_t right_position
) {
    const heap_entry left_entry = priority_heap[left_position];
    priority_heap[left_position] = priority_heap[right_position];
    priority_heap[right_position] = left_entry;

    const std::uint32_t left_target_slot =
        leaf_slot_by_node_id[priority_heap[left_position].data->target_id];
    const std::uint32_t right_target_slot =
        leaf_slot_by_node_id[priority_heap[right_position].data->target_id];
    heap_position_by_target_slot[left_target_slot] = left_position;
    heap_position_by_target_slot[right_target_slot] = right_position;
}
