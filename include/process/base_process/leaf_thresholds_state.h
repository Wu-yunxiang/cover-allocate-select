#pragma once

#include "shared/generate_evaluate_shared_state.h"

#include <cstddef>
#include <cstdint>
#include <vector>

struct leaf_thresholds_state {
    leaf_thresholds_state(
        generate_evaluate_shared_state& shared_generate_ref,
        const std::vector<std::uint32_t>& current_uncovered_leaf_ids_ref,
        const std::vector<std::uint32_t>& leaf_slot_by_node_id_ref,
        std::size_t leaf_count
    );

    const std::vector<double>& load_leaf_thresholds_by_slot() const;
    void update_current_uncovered_leaf_thresholds(bool handle_no_selectable);

    std::vector<std::uint64_t> best_target_count_by_slot;
    std::uint64_t generate_elapsed_ns = 0;
    std::uint64_t guided_elapsed_ns = 0;
    std::uint64_t generated_input_count = 0;
    std::uint64_t select_call_count = 0;
    std::uint16_t generate_slice_ratio = 0;
    std::uint16_t guided_slice_ratio = 0;

private:
    generate_evaluate_shared_state& shared_generate;
    const std::vector<std::uint32_t>& current_uncovered_leaf_ids;
    const std::vector<std::uint32_t>& leaf_slot_by_node_id;
    std::vector<double> leaf_thresholds_by_slot;
    std::vector<double> leaf_percentile_for_thresholds_by_slot;
};
