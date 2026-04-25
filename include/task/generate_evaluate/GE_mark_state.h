#pragma once

#include <cstdint>
#include <vector>

struct marked_node_score {
    std::uint32_t node_id = 0;
    double score_to_subtract = 0.0;
};

struct GE_mark_state {
    void initialize(std::uint32_t node_count);

    void clear();
    void record_marked_node(std::uint32_t node_id, double score_to_subtract);
    void erase_marked_node(std::uint32_t node_id);

    std::vector<marked_node_score> marked_node_scores;
    std::vector<std::uint32_t> marked_node_position_by_node_id;
};

extern GE_mark_state g_GE_mark_state;
