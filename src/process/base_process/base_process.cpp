#include "process/base_process/base_process.h"

#include "instrumentation/function_execution_state.h"
#include "utils/process_deadline_exceeded_error.h"
#include "utils/seed_generator.h"
#include "utils/time_utils.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cerrno>
#include <cstdio>
#include <cstring>

#include <unistd.h>

namespace {

constexpr std::uint64_t k_run_round_sync_segment_count = 100;

bool write_all(int fd, const void* buffer, std::size_t buffer_size) {
    const char* current = static_cast<const char*>(buffer);
    std::size_t remaining_size = buffer_size;
    while (remaining_size > 0) {
        const ssize_t written_size = write(fd, current, remaining_size);
        if (written_size < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        current += static_cast<std::size_t>(written_size);
        remaining_size -= static_cast<std::size_t>(written_size);
    }
    return true;
}

}

base_process::base_process(
    shared_state& shared_state_ref,
    generate_evaluate_shared_state& shared_generate_state_ref,
    std::uint64_t process_seed,
    std::uint32_t process_id,
    std::uint64_t process_deadline_ns,
    std::uint64_t target_covered_node_count
)
      : shared(shared_state_ref),
      shared_generate(shared_generate_state_ref),
      process_id(process_id),
      target_covered_node_count(target_covered_node_count),
      output_buffer(
          static_cast<std::size_t>(g_instrumentation_static.parameter_count),
          g_instrumentation_static.node_count
      ),
      optimizer_instance(
          static_cast<std::size_t>(g_instrumentation_static.parameter_count),
          output_buffer,
          process_deadline_ns
      ),
      leaf_threshold_state(
          shared_generate,
          g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids,
          g_instrumentation_static.leaf_slot_by_node_id,
          static_cast<std::size_t>(g_instrumentation_static.leaf_count)
      ) {
    g_function_execution_state.initialize(
        static_cast<std::uint32_t>(g_instrumentation_static.node_count),
        static_cast<std::uint32_t>(g_instrumentation_static.leaf_count)
    );
    g_seed_generator = new seed_generator(process_seed);

    const std::size_t leaf_count = static_cast<std::size_t>(g_instrumentation_static.leaf_count);
    round_newly_covered_leaf_ids.reserve(leaf_count);
    current_uncovered_target_history.reserve(leaf_count);
    target_history_deltas.reserve(leaf_count);

    generator = std::make_unique<input_generator>(
        g_seed_generator->next_seed(),
        static_cast<std::size_t>(g_instrumentation_static.parameter_count)
    );
    generate_evaluate_task_runner = std::make_unique<generate_evaluate_task>(
        shared_generate,
        *generator,
        local_counters.generated_count,
        process_id,
        process_deadline_ns,
        target_covered_node_count,
        output_buffer
    );
    guided_iterate_task_runner = std::make_unique<guided_iterate_task>(
        *generate_evaluate_task_runner,
        optimizer_instance,
        local_counters.guided_iterate_count,
        target_covered_node_count
    );
    self_iterate_task_runner = std::make_unique<self_iterate_task>(
        *generator,
        optimizer_instance,
        local_counters.self_iterate_count,
        target_covered_node_count
    );
    g_coverage_updater = new coverage_updater(shared, round_newly_covered_leaf_ids);
}

void base_process::write_result_output_payload_to_fd(int fd) const {
    std::string payload;
    output_buffer.serialize_to_bytes(payload);
    (void)write_all(fd, payload.data(), payload.size());
}

void base_process::append_local_process_output_to(
    std::string& merged_inputs_for_coverage_output,
    std::string& merged_no_selectable_events_output
) const {
    output_buffer.append_to(
        merged_inputs_for_coverage_output,
        merged_no_selectable_events_output
    );
}

std::uint64_t base_process::load_last_new_coverage_core_execution_elapsed_ns() const {
    return output_buffer.load_last_new_coverage_core_execution_elapsed_ns();
}

bool base_process::append_result_output_payload_from_bytes(
    const char* payload,
    std::size_t payload_size,
    std::uint64_t& out_last_new_coverage_core_execution_elapsed_ns,
    std::string& merged_inputs_for_coverage_output,
    std::string& merged_no_selectable_events_output
) {
    return process_output_buffer::append_deserialized_payload(
        payload,
        payload_size,
        out_last_new_coverage_core_execution_elapsed_ns,
        merged_inputs_for_coverage_output,
        merged_no_selectable_events_output
    );
}

void base_process::sync_round_covered_state() {
    std::vector<std::uint32_t> synced_newly_covered_all_ids;
    std::vector<std::uint32_t> synced_newly_covered_leaf_ids;

    shared.load_newly_covered_ids_since(
        last_seen_covered_all_count,
        synced_newly_covered_all_ids,
        last_seen_covered_leaf_count,
        synced_newly_covered_leaf_ids
    );

    if (synced_newly_covered_all_ids.empty() &&
        synced_newly_covered_leaf_ids.empty()) {
        return;
    }

    g_instrumentation_runtime.mark_covered_nodes(synced_newly_covered_all_ids);
    if (!synced_newly_covered_leaf_ids.empty()) {
        round_newly_covered_leaf_ids.insert(
            round_newly_covered_leaf_ids.end(),
            synced_newly_covered_leaf_ids.begin(),
            synced_newly_covered_leaf_ids.end()
        );
        g_instrumentation_runtime.erase_covered_leaves(
            synced_newly_covered_leaf_ids,
            g_instrumentation_static
        );
    }
    last_seen_covered_all_count += static_cast<std::uint64_t>(synced_newly_covered_all_ids.size());
    last_seen_covered_leaf_count += static_cast<std::uint64_t>(synced_newly_covered_leaf_ids.size());
}

run_round_result base_process::run_round(const run_round_request& request) {
    run_round_count += 1;
    leaf_threshold_state.generate_slice_ratio = request.plan.slices[0];
    leaf_threshold_state.guided_slice_ratio = request.plan.slices[1];

    const std::uint64_t generate_time_limit_ns =
        base_slice_unit_ns * static_cast<std::uint64_t>(request.plan.slices[0]);
    std::uint64_t guided_time_limit_ns =
        base_slice_unit_ns * static_cast<std::uint64_t>(request.plan.slices[1]);
    const std::uint64_t self_iterate_time_limit_ns =
        base_slice_unit_ns * static_cast<std::uint64_t>(request.plan.slices[2]);

    next_round_base_slice_unit_update_requested = false;

    run_generate_phase(generate_time_limit_ns, guided_time_limit_ns);
    for (std::uint32_t leaf_id : g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids) {
        leaf_threshold_state.best_target_count_by_slot[
            g_instrumentation_static.leaf_slot_by_node_id[leaf_id]
        ] = 0;
    }
    run_guided_phase(guided_time_limit_ns, request.mode, request.selector_snapshot);
    run_self_iterate_phase(self_iterate_time_limit_ns);
    if (next_round_base_slice_unit_update_requested) {
        shared.update_base_slice_unit_ns(requested_next_round_base_slice_unit_ns);
    }

    if (request.mode == run_round_mode::normal) {
        return run_round_result {};
    }

    return run_round_result {
        !next_round_base_slice_unit_update_requested &&
            !handle_no_selectable_next_round,
        guided_iterate_task_runner->compute_comparison_value(request.selector_snapshot)
    };
}

bool base_process::complete_pending_collection_rebuild_if_needed() {
    if (!pending_collection_rebuild_flag) {
        return false;
    }

    update_leaf_thresholds_for_round();
    generate_evaluate_task_runner->rebuild_collection_by_thresholds(
        leaf_threshold_state.load_leaf_thresholds_by_slot()
    );
    pending_collection_rebuild_flag = false;
    return true;
}

void base_process::update_leaf_thresholds_for_round() {
    if (handle_no_selectable_next_round) {
        output_buffer.append_no_selectable_event(process_id, run_round_count);
    }

    leaf_threshold_state.update_current_uncovered_leaf_thresholds(handle_no_selectable_next_round);
    handle_no_selectable_next_round = false;
}

void base_process::run_generate_phase(
    std::uint64_t time_limit_ns,
    std::uint64_t& guided_time_limit_ns
) {
    generate_evaluate_task_runner->update_covered_targets(round_newly_covered_leaf_ids);
    if (generate_evaluate_task_runner->load_collection_phase_state() ==
        collection_phase_state::collection_ready) {
        update_leaf_thresholds_for_round();
        generate_evaluate_task_runner->update_uncovered_target_thresholds(
            leaf_threshold_state.load_leaf_thresholds_by_slot()
        );
    }

    const generate_run_result run_result = generate_evaluate_task_runner->run(
        time_limit_ns, 
        total_plan_slice_count * base_slice_unit_ns / k_run_round_sync_segment_count,
        [this]() {
            sync_round_covered_state();
        }
    );
    generate_evaluate_task_runner->update_covered_targets(round_newly_covered_leaf_ids);

    leaf_threshold_state.generate_elapsed_ns = run_result.elapsed_ns;
    leaf_threshold_state.generated_input_count = run_result.generated_input_count_delta;
    if (run_result.collection_finished_this_round) {
        guided_time_limit_ns = std::max<std::uint64_t>(
            1,
            run_result.elapsed_ns *
                static_cast<std::uint64_t>(leaf_threshold_state.guided_slice_ratio) /
                static_cast<std::uint64_t>(leaf_threshold_state.generate_slice_ratio)
        );
    }
    if (generate_evaluate_task_runner->load_collection_phase_state() ==
        collection_phase_state::shared_collection_finished_pending_rebuild) {
        pending_collection_rebuild_flag = true;
    }
}

void base_process::run_guided_phase(
    std::uint64_t time_limit_ns,
    run_round_mode mode,
    const std::vector<selector_snapshot_entry>& selector_snapshot
) {
    const bool load_history_before_run = mode != run_round_mode::comparison_second;
    const bool refresh_history_base_before_run = mode != run_round_mode::comparison_second;
    const bool commit_history_after_run = mode == run_round_mode::normal;

    if (load_history_before_run) {
        const std::vector<std::uint32_t>& current_uncovered_leaf_ids =
            g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids;
        shared.load_target_history(current_uncovered_leaf_ids, current_uncovered_target_history);
    }

    guided_iterate_task_runner->prepare_for_run(
        round_newly_covered_leaf_ids,
        current_uncovered_target_history,
        selector_snapshot,
        refresh_history_base_before_run
    );

    const guided_iterate_run_result run_result = guided_iterate_task_runner->run(
        time_limit_ns,
        total_plan_slice_count * base_slice_unit_ns / k_run_round_sync_segment_count,
        [this]() {
            sync_round_covered_state();
        },
        leaf_threshold_state.best_target_count_by_slot,
        round_newly_covered_leaf_ids
    );
    if (commit_history_after_run) {
        guided_iterate_task_runner->commit_history_updates(target_history_deltas);
        shared.update_target_history_batch(target_history_deltas);
    }

    leaf_threshold_state.guided_elapsed_ns = run_result.elapsed_ns;
    leaf_threshold_state.select_call_count = run_result.guided_iterate_count_delta;
    if (run_result.next_round_base_slice_unit_update_requested) {
        next_round_base_slice_unit_update_requested = true;
        requested_next_round_base_slice_unit_ns =
            run_result.requested_next_round_base_slice_unit_ns;
    }
    if (run_result.no_selectable_target) {
        handle_no_selectable_next_round = true;
    }
}

void base_process::run_self_iterate_phase(std::uint64_t time_limit_ns) {
    self_iterate_task_runner->run(
        time_limit_ns,
        total_plan_slice_count * base_slice_unit_ns / k_run_round_sync_segment_count,
        [this]() {
            sync_round_covered_state();
        }
    );
}

bool base_process::process() {
    output_buffer.set_core_execution_start_ns(steady_clock_now_ns());

    shared.refresh_plan_if_changed(local_plan_version, process_allocation_plan);
    total_plan_slice_count = process_allocation_plan.slices[0] + process_allocation_plan.slices[1] + process_allocation_plan.slices[2];
    const std::vector<selector_snapshot_entry> empty_selector_snapshot(
        static_cast<std::size_t>(g_instrumentation_static.leaf_count)
    );

    while (!shared.load_shutdown() &&
           !g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids.empty() &&
           shared.load_covered_all_count() < target_covered_node_count) {
        if(complete_pending_collection_rebuild_if_needed()) {
            return true;
        }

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
            break;
        }

    }

    generate_evaluate_task_runner->finish_shared_collection_if_collecting();
    return false;
}
