#include "process/worker_process.h"

#include "utils/process_deadline_exceeded_error.h"

bool worker_process::process() {
    if (!base_process::process()) {
        return true;
    }

    const std::vector<selector_snapshot_entry> empty_selector_snapshot(
        static_cast<std::size_t>(g_instrumentation_static.leaf_count)
    );
    while (!shared.load_shutdown() &&
           !g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids.empty()) {
        shared.refresh_plan_if_changed(local_plan_version, process_allocation_plan);
        
        round_newly_covered_leaf_ids.clear();
        sync_round_covered_state();
        base_slice_unit_ns = shared.load_base_slice_unit_ns();
        try {
            run_round(
                run_round_request {
                    run_round_mode::normal,
                    process_allocation_plan,
                    empty_selector_snapshot
                }
            );
        } catch (const process_deadline_exceeded_error&) {
            return true;
        }
    }

    return true;
}
