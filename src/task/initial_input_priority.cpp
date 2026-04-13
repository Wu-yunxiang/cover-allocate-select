#include "task/initial_input_priority.h"

#include <cassert>
#include <utility>

initial_input_priority::initial_input_priority(
    std::size_t parameter_count_in,
    std::size_t reserved_input_slot_count
)
    : parameter_count(parameter_count_in) {
    heap.reserve(reserved_input_slot_count);
    input_records.reserve(reserved_input_slot_count);
    input_values_storage.reserve(reserved_input_slot_count * parameter_count);
}

std::uint32_t initial_input_priority::allocate_input_slot() {
    if (!free_input_slots.empty()) {
        const std::uint32_t input_slot = free_input_slots.back();
        free_input_slots.pop_back();
        return input_slot;
    }

    const std::uint32_t input_slot = static_cast<std::uint32_t>(input_records.size());
    input_records.push_back(input_record {});
    input_values_storage.resize((static_cast<std::size_t>(input_slot) + 1) * parameter_count);
    return input_slot;
}

double* initial_input_priority::input_values_mutable(std::uint32_t input_slot) {
    return input_values_storage.data() + input_offset(input_slot);
}

const double* initial_input_priority::input_values(std::uint32_t input_slot) const {
    return input_values_storage.data() + input_offset(input_slot);
}

void initial_input_priority::push(double score, std::uint32_t input_slot) {
    assert(static_cast<std::size_t>(input_slot) < input_records.size());

    initial_input_candidate candidate;
    candidate.score = score;
    candidate.input_slot = input_slot;
    heap.push_back(candidate);
    input_records[input_slot].ref_count += 1;
    sift_up(heap.size() - 1);
}

const initial_input_candidate& initial_input_priority::top() const {
    assert(!heap.empty());
    return heap.front();
}

initial_input_candidate initial_input_priority::pop_best() {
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

std::size_t initial_input_priority::size() const {
    return heap.size();
}

void initial_input_priority::clear() {
    for (const initial_input_candidate& candidate : heap) {
        decrement_ref_count(candidate.input_slot);
    }
    heap.clear();
}

void initial_input_priority::compact_by_threshold(double threshold) {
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

    heap.resize(write_index);
    heapify();
}

std::size_t initial_input_priority::input_offset(std::uint32_t input_slot) const {
    assert(static_cast<std::size_t>(input_slot) < input_records.size());
    return static_cast<std::size_t>(input_slot) * parameter_count;
}

void initial_input_priority::decrement_ref_count(std::uint32_t input_slot) {
    assert(static_cast<std::size_t>(input_slot) < input_records.size());
    assert(input_records[input_slot].ref_count != 0);

    input_records[input_slot].ref_count -= 1;
    if (input_records[input_slot].ref_count == 0) {
        free_input_slots.push_back(input_slot);
    }
}

void initial_input_priority::sift_up(std::size_t index) {
    while (index > 0) {
        const std::size_t parent_index = (index - 1) / 2;
        if (heap[parent_index].score <= heap[index].score) {
            return;
        }

        std::swap(heap[parent_index], heap[index]);
        index = parent_index;
    }
}

void initial_input_priority::sift_down(std::size_t index) {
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

void initial_input_priority::heapify() {
    if (heap.size() <= 1) {
        return;
    }

    for (std::size_t index = heap.size() / 2; index > 0; --index) {
        sift_down(index - 1);
    }
}
