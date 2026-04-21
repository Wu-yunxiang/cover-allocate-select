#pragma once

#include "instrumentation/instrumentation_state.h"
#include "process/components/decision_selector.h"
#include "process/components/optimizer.h"
#include "shared/shared_state.h"

#include <cstdint>
#include <vector>

class generate_evaluate_task;

enum class guided_iterate_run_end_reason {
    budget_exhausted,
    no_selectable_target,
};

struct guided_iterate_run_result {
    guided_iterate_run_end_reason end_reason = guided_iterate_run_end_reason::budget_exhausted;
    std::uint64_t elapsed_ns = 0;
    std::uint64_t guided_iterate_count_delta = 0;
};

class guided_iterate_task {
public:
    guided_iterate_task(
        shared_state& shared_ref,
        generate_evaluate_task& generate_evaluate_task_ref,
        optimizer& optimizer_ref,
        const instrumentation_static_state& instrumentation_static_ref,
        instrumentation_runtime_state& instrumentation_runtime_ref,
        std::uint64_t selector_seed,
        std::uint64_t& guided_iterate_count_ref
    );

    void enter_experiment_mode();
    void prepare_for_run(
        const std::vector<std::uint32_t>& newly_covered_leaf_ids,
        const std::vector<target_history_entry>& history_entries
    );
    void commit_history_updates();
    guided_iterate_run_result run(std::uint64_t time_limit_ns, bool& need_larger_base_slice);

private:
    shared_state& shared;
    generate_evaluate_task& generate_evaluate_task_instance;
    optimizer& optimizer_instance;
    decision_selector decision_selector_instance;
    std::uint64_t& guided_iterate_count;
    bool experiment_mode_entered = false;
};
