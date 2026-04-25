#include "instrumentation/function_execution_state.h"

function_execution_state g_function_execution_state;

void function_execution_state::initialize(
    std::uint32_t node_count,
    std::uint32_t leaf_count
) {
    newly_covered_node_ids.clear();
    newly_covered_leaf_ids.clear();
    newly_covered_node_ids.reserve(static_cast<std::size_t>(node_count));
    newly_covered_leaf_ids.reserve(static_cast<std::size_t>(leaf_count));
    newly_covered_node_flags.assign(static_cast<std::size_t>(node_count), 0);
    newly_covered_leaf_flags.assign(static_cast<std::size_t>(node_count), 0);
}

void function_execution_state::clear() {
    for (std::uint32_t node_id : newly_covered_node_ids) {
        newly_covered_node_flags[node_id] = 0;
    }
    for (std::uint32_t leaf_id : newly_covered_leaf_ids) {
        newly_covered_leaf_flags[leaf_id] = 0;
    }
    newly_covered_node_ids.clear();
    newly_covered_leaf_ids.clear();
}

void function_execution_state::record_newly_covered_node(std::uint32_t node_id) {
    if (newly_covered_node_flags[node_id] != 0) {
        return;
    }

    newly_covered_node_flags[node_id] = 1;
    newly_covered_node_ids.push_back(node_id);
}

void function_execution_state::record_newly_covered_leaf(std::uint32_t leaf_id) {
    if (newly_covered_leaf_flags[leaf_id] != 0) {
        return;
    }

    newly_covered_leaf_flags[leaf_id] = 1;
    newly_covered_leaf_ids.push_back(leaf_id);
}
