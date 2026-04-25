#pragma once

#include <cstdint>
#include <vector>

struct function_execution_state {
    void initialize(std::uint32_t node_count, std::uint32_t leaf_count);

    void clear();
    void record_newly_covered_node(std::uint32_t node_id);
    void record_newly_covered_leaf(std::uint32_t leaf_id);

    std::vector<std::uint32_t> newly_covered_node_ids;
    std::vector<std::uint32_t> newly_covered_leaf_ids;
    std::vector<std::uint8_t> newly_covered_node_flags;
    std::vector<std::uint8_t> newly_covered_leaf_flags;
};

extern function_execution_state g_function_execution_state;