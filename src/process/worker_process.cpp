#include "process/worker_process.h"

#include "instrumentation/instrumentation_state.h"

#include <limits>
#include <vector>

void worker_process::process() {
    std::uint64_t local_plan_version = std::numeric_limits<std::uint64_t>::max();
    allocation_plan local_plan {};
    std::uint64_t last_seen_covered_leaf_count = 0;

    std::vector<std::uint32_t> newly_covered_leaf_ids;
    std::vector<target_history_entry> target_history_snapshot;

    while (!shared.load_shutdown()) {
        shared.refresh_plan_if_changed(local_plan_version, local_plan);

        shared.load_newly_covered_leaf_ids_since(last_seen_covered_leaf_count, newly_covered_leaf_ids);
        if (!newly_covered_leaf_ids.empty()) {
            g_instrumentation_runtime.erase_covered_leaves(newly_covered_leaf_ids, g_instrumentation_static);
            last_seen_covered_leaf_count += static_cast<std::uint64_t>(newly_covered_leaf_ids.size());
        }

        const bool experiment_mode_enabled = shared.load_experiment_mode_enabled();
        const std::uint64_t base_slice_unit_ns = shared.load_base_slice_unit_ns();
        shared.load_target_history(target_history_snapshot);

        (void)local_plan;
        (void)experiment_mode_enabled;
        (void)base_slice_unit_ns;
        (void)target_history_snapshot;

        // 当前任务类还没有定义执行接口，这里先完成 worker 的共享同步与上下文刷新闭环。
        return;
    }
}
