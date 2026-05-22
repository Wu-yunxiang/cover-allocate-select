#pragma once

#include "instrumentation/instrumentation_state.h"
#include "process/base_process/leaf_thresholds_state.h"
#include "process/components/coverage_updater.h"
#include "process/components/input_generator.h"
#include "process/components/optimizer/optimizer.h"
#include "process/components/process_output_buffer.h"
#include "shared/generate_evaluate_shared_state.h"
#include "shared/shared_state.h"
#include "task/generate_evaluate/generate_evaluate_task.h"
#include "task/guided_iterate/guided_iterate_task.h"
#include "task/self_iterate_task.h"

#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

extern "C" void __function_under_cover_entry(const double* input_values);

struct local_task_counters {
    std::uint64_t generated_count = 0;
    std::uint64_t guided_iterate_count = 0;
    std::uint64_t self_iterate_count = 0;
};

enum class run_round_mode {
    normal,
    comparison_first,
    comparison_second,
};

struct run_round_request {
    run_round_mode mode = run_round_mode::normal;
    const allocation_plan& plan;
    const std::vector<selector_snapshot_entry>& selector_snapshot;
};

struct run_round_result {
    bool comparable = false;
    double comparison_value = 0.0;
};

class base_process {
public:
    explicit base_process(
        shared_state& shared_state_ref,
        generate_evaluate_shared_state& shared_generate_state_ref,
        std::uint64_t process_seed,
        std::uint32_t process_id,
        std::uint64_t process_deadline_ns,
        std::uint64_t target_covered_node_count
    );
    virtual ~base_process() = default;
    virtual bool process();
    void write_result_output_payload_to_fd(int fd) const;
    void append_local_process_output_to(
        std::string& merged_inputs_for_coverage_output,
        std::string& merged_no_selectable_events_output
    ) const;
    std::uint64_t load_last_new_coverage_core_execution_elapsed_ns() const;
    static bool append_result_output_payload_from_bytes(
        const char* payload,
        std::size_t payload_size,
        std::uint64_t& out_last_new_coverage_core_execution_elapsed_ns,
        std::string& merged_inputs_for_coverage_output,
        std::string& merged_no_selectable_events_output
    );

protected:
    run_round_result run_round(const run_round_request& request);
    void sync_round_covered_state();

    // Shared state
    shared_state& shared;
    generate_evaluate_shared_state& shared_generate;

    // Process context
    std::uint32_t process_id = 0;
    std::uint64_t target_covered_node_count = 0;
    local_task_counters local_counters;
    std::uint64_t run_round_count = 0;

    // Execution components
    process_output_buffer output_buffer;
    std::unique_ptr<input_generator> generator;
    optimizer optimizer_instance;
    std::unique_ptr<generate_evaluate_task> generate_evaluate_task_runner;
    std::unique_ptr<guided_iterate_task> guided_iterate_task_runner;
    std::unique_ptr<self_iterate_task> self_iterate_task_runner;

    // Coverage sync
    std::uint64_t last_seen_covered_all_count = 0;
    std::uint64_t last_seen_covered_leaf_count = 0;
    std::vector<std::uint32_t> round_newly_covered_leaf_ids;

    // Flags
    bool next_round_base_slice_unit_update_requested = false;
    std::uint64_t requested_next_round_base_slice_unit_ns = 0;
    bool handle_no_selectable_next_round = false;

    // Guided history
    std::vector<target_history_entry> current_uncovered_target_history;
    std::vector<target_history_delta> target_history_deltas;

    // Thresholds
    leaf_thresholds_state leaf_threshold_state;

    // Allocation plan
    std::uint64_t local_plan_version = std::numeric_limits<std::uint64_t>::max();
    allocation_plan process_allocation_plan {};
    std::uint64_t base_slice_unit_ns = 0;

private:
    void update_leaf_thresholds_for_round();
    void run_generate_phase(
        std::uint64_t time_limit_ns,
        std::uint64_t& guided_time_limit_ns
    );
    void run_guided_phase(
        std::uint64_t time_limit_ns,
        run_round_mode mode,
        const std::vector<selector_snapshot_entry>& selector_snapshot
    );
    void run_self_iterate_phase(std::uint64_t time_limit_ns);
    bool complete_pending_collection_rebuild_if_needed();

    bool pending_collection_rebuild_flag = false;
    std::uint64_t total_plan_slice_count = 0;
};
