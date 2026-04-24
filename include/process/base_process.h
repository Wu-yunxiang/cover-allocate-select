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
#include "utils/seed_generator.h"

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
    void load_non_experiment_plan_once();
    void build_non_experiment_schedule();
    void sync_shared_covered_into_runtime();
    void clear_round_new_coverage();
    void handle_base_slice_feedback(bool need_larger_base_slice, std::uint64_t observed_base_slice_unit_ns);
    std::vector<double> build_leaf_thresholds_by_slot(bool force_large_thresholds) const;

    shared_state& shared;
    generate_evaluate_shared_state& shared_generate;
    std::uint32_t process_id = 0;
    std::unique_ptr<seed_generator> seed_generator_instance;
    local_task_counters local_counters;
    input_generator generator;
    optimizer optimizer_instance;
    generate_evaluate_task generate_evaluate_task_runner;
    guided_iterate_task guided_iterate_task_runner;
    self_iterate_task self_iterate_task_runner;
    coverage_updater coverage_updater_instance;
    std::uint64_t last_seen_covered_leaf_count = 0;
    std::vector<std::uint32_t> round_newly_covered_leaf_ids;
    allocation_plan non_experiment_plan {};
    std::vector<std::uint8_t> non_experiment_schedule;
    std::vector<target_history_entry> target_history_snapshot;
    std::vector<target_history_delta> guided_history_deltas_buffer;
    std::uint64_t last_round_uncovered_leaf_count = 0;
    std::uint64_t last_round_generated_input_count = 0;
    std::uint64_t last_round_random_attempt_count = 0;
    bool force_large_thresholds_next_round = false;
};
