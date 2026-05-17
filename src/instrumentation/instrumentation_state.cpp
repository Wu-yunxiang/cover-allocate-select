#include "instrumentation/instrumentation_state.h"

#include <algorithm>
#include <fstream>

instrumentation_static_state g_instrumentation_static;
instrumentation_runtime_state g_instrumentation_runtime;

void instrumentation_runtime_state::mark_covered_nodes(
    const std::vector<std::uint32_t>& node_ids
) {
    for (std::uint32_t node_id : node_ids) {
        if (covered_node_flags[node_id] != 0) {
            continue;
        }
        covered_node_flags[node_id] = 1;
        covered_node_count += 1;
    }
}

void instrumentation_runtime_state::mark_covered_leaf_paths(
    const std::vector<std::uint32_t>& leaf_ids,
    const instrumentation_static_state& static_state
) {
    for (std::uint32_t leaf_id : leaf_ids) {
        if (covered_node_flags[leaf_id] != 0) {
            continue;
        }
        const std::vector<std::uint32_t>& ancestors =
            static_state.ancestor_nodes_by_leaf_id[leaf_id];
        for (std::uint32_t node_id : ancestors) {
            if (covered_node_flags[node_id] != 0) {
                continue;
            }
            covered_node_flags[node_id] = 1;
            covered_node_count += 1;
        }
    }
}

bool uncovered_leaves::erase_leaf(std::uint32_t leaf_id) {
    const std::uint32_t position = leaf_position_by_node_id[leaf_id];
    if (position == k_invalid_node_id) {
        return false;
    }

    const std::uint32_t last_leaf_id = leaf_ids.back();
    leaf_ids[position] = last_leaf_id;
    leaf_position_by_node_id[last_leaf_id] = position;
    leaf_ids.pop_back();
    leaf_position_by_node_id[leaf_id] = k_invalid_node_id;
    return true;
}

void instrumentation_runtime_state::erase_covered_leaves(
    const std::vector<std::uint32_t>& leaf_ids,
    const instrumentation_static_state& static_state
) {
    for (std::uint32_t leaf_id : leaf_ids) {
        if (!uncovered_leaf_ids.erase_leaf(leaf_id)) {
            continue;
        }
        const std::vector<std::uint32_t>& ancestors = static_state.ancestor_nodes_by_leaf_id[leaf_id];
        for (std::uint32_t node_id : ancestors) {
            uncovered_leaves_by_node[node_id].erase_leaf(leaf_id);
        }
    }
}

void initialize_instrumentation_state(const std::string& result_file_path) {
    std::ifstream input(result_file_path);

    std::uint64_t parameter_count = 0;
    std::uint64_t node_count = 0;
    input >> parameter_count;
    input >> node_count;

    g_instrumentation_static.parameter_count = parameter_count;
    g_instrumentation_static.node_count = node_count;
    g_instrumentation_static.leaf_count = 0;
    g_instrumentation_static.branch_count = static_cast<std::uint32_t>(node_count / 2);
    g_instrumentation_static.root_node_ids.clear();
    g_instrumentation_static.depth_by_node.assign(node_count, 0);
    g_instrumentation_static.parent_of_node.assign(node_count, k_invalid_node_id);
    g_instrumentation_static.children_of_node.assign(node_count, {});
    g_instrumentation_static.is_leaf_node.assign(node_count, false);
    g_instrumentation_static.leaf_node_ids.clear();
    g_instrumentation_static.leaf_slot_by_node_id.assign(node_count, k_invalid_node_id);
    g_instrumentation_static.ancestor_nodes_by_leaf_id.assign(node_count, {});
    g_instrumentation_static.ancestor_index_by_node_id_for_leaf_id.assign(node_count, {});

    std::uint32_t parent = 0;
    std::uint32_t child = 0;
    while (input >> parent >> child) {
        g_instrumentation_static.parent_of_node[child] = parent;
        g_instrumentation_static.children_of_node[parent].push_back(child);
    }

    for (std::uint32_t node_id = 0; node_id < node_count; ++node_id) {
        if (g_instrumentation_static.parent_of_node[node_id] == k_invalid_node_id) {
            g_instrumentation_static.root_node_ids.push_back(node_id);
        }
        if (g_instrumentation_static.children_of_node[node_id].empty()) {
            g_instrumentation_static.is_leaf_node[node_id] = true;
            g_instrumentation_static.leaf_node_ids.push_back(node_id);
        }
    }

    std::vector<std::uint32_t> node_stack = g_instrumentation_static.root_node_ids;
    while (!node_stack.empty()) {
        const std::uint32_t node_id = node_stack.back();
        node_stack.pop_back();
        const std::uint32_t child_depth = g_instrumentation_static.depth_by_node[node_id] + 1;
        for (std::uint32_t child_id : g_instrumentation_static.children_of_node[node_id]) {
            g_instrumentation_static.depth_by_node[child_id] = child_depth;
            node_stack.push_back(child_id);
        }
    }

    g_instrumentation_static.leaf_count = g_instrumentation_static.leaf_node_ids.size();
    for (std::uint32_t leaf_slot = 0; leaf_slot < g_instrumentation_static.leaf_node_ids.size(); ++leaf_slot) {
        g_instrumentation_static.leaf_slot_by_node_id[g_instrumentation_static.leaf_node_ids[leaf_slot]] = leaf_slot;
    }

    for (std::uint32_t leaf_id : g_instrumentation_static.leaf_node_ids) {
        std::uint32_t current = leaf_id;
        std::vector<std::uint32_t>& ancestors =
            g_instrumentation_static.ancestor_nodes_by_leaf_id[leaf_id];
        while (current != k_invalid_node_id) {
            ancestors.push_back(current);
            current = g_instrumentation_static.parent_of_node[current];
        }
        std::reverse(ancestors.begin(), ancestors.end());

        std::vector<std::uint32_t>& ancestor_index_by_node_id =
            g_instrumentation_static.ancestor_index_by_node_id_for_leaf_id[leaf_id];
        ancestor_index_by_node_id.assign(node_count, k_invalid_node_id);
        for (std::uint32_t index = 0; index < ancestors.size(); ++index) {
            ancestor_index_by_node_id[ancestors[index]] = index;
        }
    }

    g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids = g_instrumentation_static.leaf_node_ids;
    g_instrumentation_runtime.uncovered_leaf_ids.leaf_position_by_node_id.assign(node_count, k_invalid_node_id);
    g_instrumentation_runtime.covered_node_flags.assign(node_count, 0);
    g_instrumentation_runtime.covered_node_count = 0;
    for (std::uint32_t index = 0; index < g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids.size(); ++index) {
        g_instrumentation_runtime.uncovered_leaf_ids.leaf_position_by_node_id[
            g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids[index]
        ] = index;
    }
    g_instrumentation_runtime.uncovered_leaves_by_node.clear();
    g_instrumentation_runtime.uncovered_leaves_by_node.resize(node_count);

    for (std::uint32_t node_id = 0; node_id < node_count; ++node_id) {
        g_instrumentation_runtime.uncovered_leaves_by_node[node_id].leaf_ids.clear();
        g_instrumentation_runtime.uncovered_leaves_by_node[node_id].leaf_position_by_node_id.assign(
            node_count,
            k_invalid_node_id
        );
    }

    for (std::uint32_t leaf_id : g_instrumentation_static.leaf_node_ids) {
        const std::vector<std::uint32_t>& ancestors =
            g_instrumentation_static.ancestor_nodes_by_leaf_id[leaf_id];
        for (std::uint32_t node_id : ancestors) {
            uncovered_leaves& uncovered = g_instrumentation_runtime.uncovered_leaves_by_node[node_id];
            uncovered.leaf_position_by_node_id[leaf_id] = static_cast<std::uint32_t>(uncovered.leaf_ids.size());
            uncovered.leaf_ids.push_back(leaf_id);
        }
    }
}
