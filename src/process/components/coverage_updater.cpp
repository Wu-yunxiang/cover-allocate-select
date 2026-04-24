#include "process/components/coverage_updater.h"

#include "instrumentation/instrumentation_state.h"
#include "task/generate_evaluate/generate_evaluate_task.h"

#include <chrono>

namespace {

std::uint64_t load_now_ns() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count()
    );
}

}

coverage_updater::coverage_updater(
    shared_state& shared_ref,
    std::vector<std::uint32_t>& round_newly_covered_leaf_ids_ref,
    generate_evaluate_task& generate_evaluate_task_ref
)
    : shared(shared_ref),
      round_newly_covered_leaf_ids(round_newly_covered_leaf_ids_ref),
      generate_evaluate_task_instance(generate_evaluate_task_ref) {}

void coverage_updater::update_new_coverage(
    const std::vector<std::uint32_t>& newly_covered_all_ids,
    const std::vector<std::uint32_t>& newly_covered_leaf_ids
) {
    std::vector<std::uint32_t> fresh_local_leaf_ids;
    fresh_local_leaf_ids.reserve(newly_covered_leaf_ids.size());
    for (std::uint32_t leaf_id : newly_covered_leaf_ids) {
        if (g_instrumentation_runtime.uncovered_leaf_ids.leaf_position_by_node_id[leaf_id] ==
            k_invalid_node_id) {
            continue;
        }

        fresh_local_leaf_ids.push_back(leaf_id);
    }

    shared.mark_covered_all_and_append_leaf(
        newly_covered_all_ids,
        fresh_local_leaf_ids,
        load_now_ns()
    );

    if (fresh_local_leaf_ids.empty()) {
        return;
    }

    g_instrumentation_runtime.erase_covered_leaves(
        fresh_local_leaf_ids,
        g_instrumentation_static
    );
    generate_evaluate_task_instance.update_covered_targets(fresh_local_leaf_ids);
    round_newly_covered_leaf_ids.insert(
        round_newly_covered_leaf_ids.end(),
        fresh_local_leaf_ids.begin(),
        fresh_local_leaf_ids.end()
    );
}
