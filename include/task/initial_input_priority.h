#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

struct initial_input_candidate {
    double score = 0.0;
    std::uint32_t input_slot = 0;
};

struct input_record {
    std::uint32_t ref_count = 0;
};

class initial_input_priority {
public:
    explicit initial_input_priority(std::size_t parameter_count, std::size_t reserved_input_slot_count = 1000);

    std::uint32_t allocate_input_slot();
    double* input_values_mutable(std::uint32_t input_slot);
    const double* input_values(std::uint32_t input_slot) const;

    void push(double score, std::uint32_t input_slot);
    const initial_input_candidate& top() const;
    initial_input_candidate pop_best();

    std::size_t size() const;

    void clear();
    void compact_by_threshold(double threshold);

private:
    std::size_t input_offset(std::uint32_t input_slot) const;
    void decrement_ref_count(std::uint32_t input_slot);
    void sift_up(std::size_t index);
    void sift_down(std::size_t index);
    void heapify();

    std::vector<initial_input_candidate> heap;
    std::vector<input_record> input_records;
    std::vector<double> input_values_storage;
    std::deque<std::uint32_t> free_input_slots;
    std::size_t parameter_count = 0;
};
