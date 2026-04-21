#pragma once

#include "instrumentation/instrumentation_state.h"
#include "process/components/coverage_feedback_sink.h"
#include "process/components/input_generator.h"
#include "process/components/optimizer.h"
#include "shared/generate_evaluate_shared_state.h"
#include "shared/shared_state.h"
#include "task/generate_evaluate/generate_evaluate_task.h"
#include "task/guided_iterate_task.h"
#include "task/self_iterate_task.h"

#include <cstdint>
#include <vector>

extern "C" void __function_under_cover_entry(const double* input_values);

struct local_task_counters {
    std::uint64_t generated_count = 0;
    std::uint64_t guided_iterate_count = 0;
    std::uint64_t self_iterate_count = 0;
};

class base_process : public coverage_feedback_sink {
public:
    explicit base_process(
        shared_state& shared_state_ref,
        generate_evaluate_shared_state& shared_generate_state_ref,
        std::uint64_t root_seed,
        std::uint32_t process_id
    );
    virtual ~base_process() = default;

    virtual void process();

    void record_new_coverage(
        const std::vector<std::uint32_t>& newly_covered_all_ids,
        const std::vector<std::uint32_t>& newly_covered_leaf_ids,
        std::uint64_t now_ns
    ) override;

protected:
    shared_state& shared;
    generate_evaluate_shared_state& shared_generate;

    local_task_counters local_counters;
    input_generator generate_input_generator;
    input_generator self_iterate_input_generator;
    optimizer optimizer_instance;

    instrumentation_runtime_state runtime_synced_from_shared;
    instrumentation_runtime_state runtime_for_current_round;

    generate_evaluate_task generate_evaluate_task_runner;
    guided_iterate_task guided_iterate_task_runner;
    self_iterate_task self_iterate_task_runner;

private:
    void load_non_experiment_plan_once();
    void build_non_experiment_schedule();
    void sync_shared_covered_into_runtime_baseline();
    void clear_round_new_coverage();
    void clear_guided_pending_covered();
    void handle_base_slice_feedback(bool need_larger_base_slice, std::uint64_t observed_base_slice_unit_ns);
    std::vector<double> build_thresholds_for(
        const std::vector<std::uint32_t>& uncovered_leaf_ids,
        bool force_large_thresholds
    ) const;

    std::uint32_t local_process_id = 0;
    std::uint64_t last_seen_covered_leaf_count = 0;

    allocation_plan non_experiment_plan {};
    std::vector<std::uint8_t> non_experiment_schedule;

    std::vector<std::uint32_t> round_newly_covered_all_ids;
    std::vector<std::uint8_t> round_newly_covered_all_flags_by_node_id;
    std::vector<std::uint32_t> round_newly_covered_leaf_ids;
    std::vector<std::uint32_t> guided_pending_covered_leaf_ids;
    std::vector<target_history_entry> target_history_snapshot;

    std::uint64_t last_round_uncovered_leaf_count = 0;
    std::uint64_t last_round_generated_input_count = 0;
    std::uint64_t last_round_random_attempt_count = 0;
    std::vector<std::uint64_t> last_round_greedy_pick_count_by_leaf_slot;
    bool force_large_thresholds_next_round = false;
};
