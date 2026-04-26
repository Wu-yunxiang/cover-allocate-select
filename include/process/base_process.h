#pragma once

#include "instrumentation/instrumentation_state.h"
#include "process/components/coverage_updater.h"
#include "process/components/input_generator.h"
#include "process/components/optimizer.h"
#include "shared/generate_evaluate_shared_state.h"
#include "shared/shared_state.h"
#include "task/generate_evaluate/generate_evaluate_task.h"
#include "task/guided_iterate/guided_iterate_task.h"
#include "task/self_iterate_task.h"

#include <cstdint>
#include <memory>
#include <vector>

extern "C" void __function_under_cover_entry(const double* input_values);

struct local_task_counters {
    std::uint64_t generated_count = 0;
    std::uint64_t guided_iterate_count = 0;
    std::uint64_t self_iterate_count = 0;
};

class base_process {
public:
    explicit base_process(
        shared_state& shared_state_ref,
        generate_evaluate_shared_state& shared_generate_state_ref,
        std::uint64_t process_seed,
        std::uint32_t process_id
    );
    virtual ~base_process() = default;

    virtual void process();

protected:
    void load_process_allocation_plan();
    void sync_shared_covered_into_runtime();
    bool handle_experiment_transition(std::uint64_t now_ns);
    void rebuild_leaf_thresholds_for_round();
    generate_run_result run_generate_phase(
        std::uint64_t time_limit_ns,
        std::uint64_t base_slice_unit_ns
    );
    guided_iterate_run_result run_guided_phase(
        std::uint64_t time_limit_ns,
        std::uint64_t base_slice_unit_ns
    );
    self_iterate_run_result run_self_iterate_phase(
        std::uint64_t time_limit_ns,
        std::uint64_t base_slice_unit_ns
    );

    shared_state& shared;
    generate_evaluate_shared_state& shared_generate;
    std::uint32_t process_id = 0;
    local_task_counters local_counters;
    std::unique_ptr<input_generator> generator;
    optimizer optimizer_instance;
    std::unique_ptr<generate_evaluate_task> generate_evaluate_task_runner;
    std::unique_ptr<guided_iterate_task> guided_iterate_task_runner;
    std::unique_ptr<self_iterate_task> self_iterate_task_runner;
    std::uint64_t last_seen_covered_leaf_count = 0;
    std::vector<std::uint32_t> round_newly_covered_leaf_ids;
    allocation_plan process_allocation_plan {};
    std::vector<double> leaf_thresholds_by_slot;
    std::vector<std::uint64_t> round_best_target_count_by_slot;
    std::vector<std::uint64_t> last_round_best_target_count_by_slot;
    std::vector<target_history_entry> target_history_snapshot;
    std::vector<target_history_delta> guided_history_deltas_buffer;
    std::uint64_t last_round_generate_elapsed_ns = 0;
    std::uint64_t last_round_guided_elapsed_ns = 0;
    std::uint64_t last_round_generated_input_count = 0;
    std::uint64_t last_round_select_call_count = 0;
    std::uint64_t last_round_uncovered_leaf_count = 0;
    bool phase_requested_larger_base_slice = false;
    bool force_large_thresholds_next_round = false;
};
