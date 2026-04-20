#include "process/components/decision_selector.h"

#include "task/generate_evaluate/generate_evaluate_task.h"

#include <cassert>
#include <limits>

namespace {

constexpr std::uint32_t k_invalid_heap_position = k_invalid_node_id;

}

decision_selector::decision_selector(
    shared_state& shared_ref,
    const instrumentation_static_state& instrumentation_static_ref,
    instrumentation_runtime_state& instrumentation_runtime_ref,
    generate_evaluate_task& generate_evaluate_task_ref,
    std::uint64_t seed
)
    : shared(shared_ref),
      instrumentation_static(instrumentation_static_ref),
      instrumentation_runtime(instrumentation_runtime_ref),
      generate_evaluate_task_instance(generate_evaluate_task_ref),
      engine(seed),
      last_seen_runtime_uncovered_target_count(
          static_cast<std::uint64_t>(instrumentation_runtime_ref.uncovered_leaf_ids.leaf_ids.size())
      ),
      target_data_by_slot(static_cast<std::size_t>(instrumentation_static_ref.leaf_count)),
      heap_position_by_target_slot(
          static_cast<std::size_t>(instrumentation_static_ref.leaf_count),
          k_invalid_heap_position
      ) {
    for (std::uint32_t target_slot = 0;
         target_slot < static_cast<std::uint32_t>(instrumentation_static_ref.leaf_count);
         ++target_slot) {
        target_data& data = target_data_by_slot[target_slot];
        data.target_id = instrumentation_static_ref.leaf_node_ids[target_slot];
        data.condition_count = instrumentation_static_ref.depth_by_node[data.target_id] + 1;
    }
}

bool decision_selector::select_target_input(
    std::uint32_t& target_id,
    double* output_input_buffer,
    double& output_score
) {
    if ((engine() & 1ULL) == 0) {
        const std::vector<std::uint32_t>& uncovered_leaf_ids =
            instrumentation_runtime.uncovered_leaf_ids.leaf_ids;
        if (uncovered_leaf_ids.empty()) {
            return false;
        }

        std::uniform_int_distribution<std::size_t> distribution(
            0,
            uncovered_leaf_ids.size() - 1
        );
        target_id = uncovered_leaf_ids[distribution(engine)];
    } else {
        if (priority_heap.empty()) {
            return false;
        }

        target_id = priority_heap.front().data->target_id;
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
        const std::uint32_t target_slot = instrumentation_static.leaf_slot_by_node_id[target_id];

        target_data& data = target_data_by_slot[target_slot];
        data.initial_input_values = nullptr;
        data.top1_score = 0.0;
        remove_target_slot_from_heap(target_slot);
        return false;
    }

    const std::uint32_t target_slot = instrumentation_static.leaf_slot_by_node_id[target_id];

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

void decision_selector::update_top1(
    std::uint32_t target_id,
    const double* input_values,
    double top1_score
) {
    const std::uint32_t target_slot = instrumentation_static.leaf_slot_by_node_id[target_id];

    target_data& data = target_data_by_slot[target_slot];
    data.initial_input_values = input_values;
    data.top1_score = top1_score;
}

void decision_selector::update_top1_batch(
    const std::vector<head_changed_target>& head_changed_targets
) {
    for (const head_changed_target& head_changed_target : head_changed_targets) {
        update_top1(
            head_changed_target.target_id,
            head_changed_target.input_values,
            head_changed_target.top1_score
        );
    }
}

void decision_selector::update_after_iteration(
    std::uint32_t target_id,
    double progress_ratio,
    bool count_failure
) {
    const std::uint32_t target_slot = instrumentation_static.leaf_slot_by_node_id[target_id];

    target_data& data = target_data_by_slot[target_slot];
    data.pending_progress_ratio_sum_delta += progress_ratio;
    data.pending_sample_count_delta += 1;
    if (count_failure) {
        data.pending_failure_count_delta += 1;
    }

    update_heap_for_target_slot(target_slot);
}

void decision_selector::update_covered_targets() {
    const std::uint64_t current_uncovered_target_count = static_cast<std::uint64_t>(
        instrumentation_runtime.uncovered_leaf_ids.leaf_ids.size()
    );
    if (current_uncovered_target_count == last_seen_runtime_uncovered_target_count) {
        return;
    }
    assert(current_uncovered_target_count <= last_seen_runtime_uncovered_target_count);

    const std::vector<std::uint32_t>& leaf_position_by_node_id =
        instrumentation_runtime.uncovered_leaf_ids.leaf_position_by_node_id;
    for (std::uint32_t target_slot = 0;
         target_slot < static_cast<std::uint32_t>(target_data_by_slot.size());
         ++target_slot) {
        target_data& data = target_data_by_slot[target_slot];
        if (leaf_position_by_node_id[data.target_id] != k_invalid_node_id) {
            continue;
        }

        data.initial_input_values = nullptr;
        data.top1_score = 0.0;
        remove_target_slot_from_heap(target_slot);
    }

    last_seen_runtime_uncovered_target_count = current_uncovered_target_count;
}

void decision_selector::refresh_from_history(
    const std::vector<target_history_entry>& history_entries
) {
    for (target_data& data : target_data_by_slot) {
        const target_history_entry& history_entry = history_entries[data.target_id];
        data.progress_ratio_sum_base = history_entry.progress_ratio_sum;
        data.sample_count_base = history_entry.sample_count;
        data.failure_count_base = history_entry.failure_count;
        data.pending_progress_ratio_sum_delta = 0.0;
        data.pending_sample_count_delta = 0;
        data.pending_failure_count_delta = 0;
    }

    rebuild_heap();
}

void decision_selector::commit_history_updates() {
    std::vector<std::uint32_t> single_target_id(1, 0);

    for (target_data& data : target_data_by_slot) {
        if (data.pending_progress_ratio_sum_delta == 0.0 &&
            data.pending_sample_count_delta == 0 &&
            data.pending_failure_count_delta == 0) {
            continue;
        }

        single_target_id[0] = data.target_id;
        shared.update_target_history(
            single_target_id,
            data.pending_progress_ratio_sum_delta,
            data.pending_sample_count_delta,
            data.pending_failure_count_delta
        );

        data.progress_ratio_sum_base += data.pending_progress_ratio_sum_delta;
        data.sample_count_base += data.pending_sample_count_delta;
        data.failure_count_base += data.pending_failure_count_delta;
        data.pending_progress_ratio_sum_delta = 0.0;
        data.pending_sample_count_delta = 0;
        data.pending_failure_count_delta = 0;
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

void decision_selector::rebuild_heap() {
    priority_heap.clear();
    std::fill(
        heap_position_by_target_slot.begin(),
        heap_position_by_target_slot.end(),
        k_invalid_heap_position
    );

    for (std::uint32_t target_slot = 0;
         target_slot < static_cast<std::uint32_t>(target_data_by_slot.size());
         ++target_slot) {
        if (target_data_by_slot[target_slot].initial_input_values == nullptr) {
            continue;
        }

        insert_target_slot_into_heap(target_slot);
    }
}

void decision_selector::update_heap_for_target_slot(std::uint32_t target_slot) {
    const target_data& data = target_data_by_slot[target_slot];
    if (data.initial_input_values == nullptr) {
        remove_target_slot_from_heap(target_slot);
        return;
    }

    const std::uint32_t heap_position = heap_position_by_target_slot[target_slot];
    if (heap_position == k_invalid_heap_position) {
        insert_target_slot_into_heap(target_slot);
        return;
    }

    priority_heap[heap_position].priority_value = compute_priority_value(data);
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
        instrumentation_static.leaf_slot_by_node_id[priority_heap[heap_position].data->target_id];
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
        instrumentation_static.leaf_slot_by_node_id[priority_heap[left_position].data->target_id];
    const std::uint32_t right_target_slot =
        instrumentation_static.leaf_slot_by_node_id[priority_heap[right_position].data->target_id];
    heap_position_by_target_slot[left_target_slot] = left_position;
    heap_position_by_target_slot[right_target_slot] = right_position;
}
