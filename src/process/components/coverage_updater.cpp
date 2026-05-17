#include "process/components/coverage_updater.h"

#include "instrumentation/function_execution_state.h"
#include "instrumentation/instrumentation_state.h"

coverage_updater::coverage_updater(
    shared_state& shared_ref,
    std::vector<std::uint32_t>& round_newly_covered_leaf_ids_ref
)
    : shared(shared_ref),
      round_newly_covered_leaf_ids(round_newly_covered_leaf_ids_ref) {}

std::uint32_t coverage_updater::update_new_coverage() {
    if (g_function_execution_state.newly_covered_node_ids.empty()) {
        return 0;
    }

    const std::uint32_t new_global_covered_count =
        shared.mark_covered_all_and_append_leaf(
        g_function_execution_state.newly_covered_node_ids,
        g_function_execution_state.newly_covered_leaf_ids
    );

    g_instrumentation_runtime.mark_covered_nodes(
        g_function_execution_state.newly_covered_node_ids
    );
    g_instrumentation_runtime.erase_covered_leaves(
        g_function_execution_state.newly_covered_leaf_ids,
        g_instrumentation_static
    );
    round_newly_covered_leaf_ids.insert(
        round_newly_covered_leaf_ids.end(),
        g_function_execution_state.newly_covered_leaf_ids.begin(),
        g_function_execution_state.newly_covered_leaf_ids.end()
    );
    return new_global_covered_count;
}
