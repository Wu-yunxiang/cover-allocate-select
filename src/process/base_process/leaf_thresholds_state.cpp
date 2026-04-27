#include "process/base_process/leaf_thresholds_state.h"

#include "task/generate_evaluate/generate_evaluate_constants.h"

leaf_thresholds_state::leaf_thresholds_state(
    generate_evaluate_shared_state& shared_generate_ref,
    const std::vector<std::uint32_t>& current_uncovered_leaf_ids_ref,
    const std::vector<std::uint32_t>& leaf_slot_by_node_id_ref,
    std::size_t leaf_count
)
    : best_target_count_by_slot(leaf_count, 0),
      shared_generate(shared_generate_ref),
      current_uncovered_leaf_ids(current_uncovered_leaf_ids_ref),
      leaf_slot_by_node_id(leaf_slot_by_node_id_ref),
      leaf_thresholds_by_slot(leaf_count, k_padding_score) {}

const std::vector<double>& leaf_thresholds_state::load_leaf_thresholds_by_slot() const {
    return leaf_thresholds_by_slot;
}

void leaf_thresholds_state::update_current_uncovered_leaf_thresholds() {
    if (current_uncovered_leaf_ids.empty()) {
        return;
    }

    for (std::uint32_t leaf_id : current_uncovered_leaf_ids) {
        const std::uint32_t leaf_slot = leaf_slot_by_node_id[leaf_id];
        leaf_thresholds_by_slot[leaf_slot] =
            shared_generate.query_threshold_by_percentile(
                leaf_slot,
                (((static_cast<double>(select_call_count) /
                   static_cast<double>(current_uncovered_leaf_ids.size())) *
                      2.0 +
                  static_cast<double>(best_target_count_by_slot[leaf_slot]) / 2.0) /
                 static_cast<double>(generated_input_count)) *
                    (static_cast<double>(guided_slice_ratio) /
                     static_cast<double>(guided_elapsed_ns)) /
                    (static_cast<double>(generate_slice_ratio) /
                     static_cast<double>(generate_elapsed_ns))
            );
    }
}

void leaf_thresholds_state::fill_large_thresholds() {
    for (std::uint32_t leaf_id : current_uncovered_leaf_ids) {
        leaf_thresholds_by_slot[leaf_slot_by_node_id[leaf_id]] = k_padding_score;
    }
}
