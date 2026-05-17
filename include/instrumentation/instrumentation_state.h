#pragma once

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

inline constexpr std::uint32_t k_invalid_node_id = std::numeric_limits<std::uint32_t>::max();

struct uncovered_leaves {
    std::vector<std::uint32_t> leaf_ids;
    std::vector<std::uint32_t> leaf_position_by_node_id;

    bool erase_leaf(std::uint32_t leaf_id);
};

struct instrumentation_static_state {
    std::uint64_t parameter_count = 0;
    std::uint64_t node_count = 0;
    std::uint64_t leaf_count = 0;
    std::uint32_t branch_count = 0;

    std::vector<std::uint32_t> root_node_ids;
    std::vector<std::uint32_t> depth_by_node;
    std::vector<std::uint32_t> parent_of_node;
    std::vector<std::vector<std::uint32_t>> children_of_node;
    std::vector<bool> is_leaf_node;
    std::vector<std::uint32_t> leaf_node_ids;
    std::vector<std::uint32_t> leaf_slot_by_node_id;
    std::vector<std::vector<std::uint32_t>> ancestor_nodes_by_leaf_id;
    std::vector<std::vector<std::uint32_t>> ancestor_index_by_node_id_for_leaf_id;
};

struct instrumentation_runtime_state {
    uncovered_leaves uncovered_leaf_ids;
    std::vector<uncovered_leaves> uncovered_leaves_by_node;

    std::vector<std::uint8_t> covered_node_flags;
    std::uint64_t covered_node_count = 0;

    void mark_covered_nodes(const std::vector<std::uint32_t>& node_ids);
    void mark_covered_leaf_paths(
        const std::vector<std::uint32_t>& leaf_ids,
        const instrumentation_static_state& static_state
    );

    void erase_covered_leaves(
        const std::vector<std::uint32_t>& leaf_ids,
        const instrumentation_static_state& static_state
    );
};

extern instrumentation_static_state g_instrumentation_static;
extern instrumentation_runtime_state g_instrumentation_runtime;

void initialize_instrumentation_state(const std::string& result_file_path);
