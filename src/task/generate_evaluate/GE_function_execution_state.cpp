#include "task/generate_evaluate/GE_function_execution_state.h"

#include <limits>

namespace {
constexpr std::uint32_t k_invalid_marked_node_position =
    std::numeric_limits<std::uint32_t>::max();
}

GE_function_execution_state g_GE_function_execution_state;

void GE_function_execution_state::initialize(
    std::uint32_t node_count,
    std::uint32_t leaf_count
) {
    function_execution_state::initialize(node_count, leaf_count);
    marked_node_scores.clear();
    marked_node_scores.reserve(static_cast<std::size_t>(node_count));
    marked_node_position_by_node_id.assign(
        static_cast<std::size_t>(node_count),
        k_invalid_marked_node_position
    );
}

void GE_function_execution_state::clear() {
    function_execution_state::clear();
    for (const marked_node_score& marked_node_score : marked_node_scores) {
        marked_node_position_by_node_id[marked_node_score.node_id] =
            k_invalid_marked_node_position;
    }
    marked_node_scores.clear();
}

void GE_function_execution_state::record_marked_node(
    std::uint32_t node_id,
    double score_to_subtract
) {
    std::uint32_t& marked_node_position = marked_node_position_by_node_id[node_id];
    if (marked_node_position == k_invalid_marked_node_position) {
        marked_node_position = static_cast<std::uint32_t>(marked_node_scores.size());
        marked_node_scores.push_back(marked_node_score {node_id, score_to_subtract});
        return;
    }

    if (score_to_subtract > marked_node_scores[marked_node_position].score_to_subtract) {
        marked_node_scores[marked_node_position].score_to_subtract = score_to_subtract;
    }
}

void GE_function_execution_state::erase_marked_node(std::uint32_t node_id) {
    std::uint32_t& erased_position = marked_node_position_by_node_id[node_id];
    if (erased_position == k_invalid_marked_node_position) {
        return;
    }

    const marked_node_score moved_marked_node_score = marked_node_scores.back();
    marked_node_scores[erased_position] = moved_marked_node_score;
    marked_node_position_by_node_id[moved_marked_node_score.node_id] = erased_position;
    marked_node_scores.pop_back();
    erased_position = k_invalid_marked_node_position;
}
