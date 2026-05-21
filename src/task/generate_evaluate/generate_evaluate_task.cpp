#include "task/generate_evaluate/generate_evaluate_task.h"
#include "task/generate_evaluate/generate_evaluate_constants.h"
#include "instrumentation/function_execution_state.h"
#include "instrumentation/insert_module/pen_runtime.h"
#include "task/generate_evaluate/GE_mark_state.h"
#include "utils/process_deadline_exceeded_error.h"
#include "utils/time_utils.h"

#include <algorithm>
#include <cassert>

extern "C" void __function_under_cover_entry(const double* input_values);

generate_evaluate_task::generate_evaluate_task(
    generate_evaluate_shared_state& shared_generate_state_ref,
    input_generator& input_generator_ref,
    std::uint64_t& generated_count_ref,
    std::uint32_t process_id,
    std::uint64_t process_deadline_ns,
    std::uint64_t target_covered_node_count,
    process_output_buffer& output_buffer_ref
)
    : shared_generate_state(shared_generate_state_ref),
      input_generator_instance(input_generator_ref),
      generated_count(generated_count_ref),
      initial_input_priority_state(
          static_cast<std::size_t>(g_instrumentation_static.parameter_count),
          static_cast<std::uint32_t>(g_instrumentation_static.leaf_count),
          g_instrumentation_static.leaf_slot_by_node_id,
          g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids
      ),
      next_shared_score_index_by_leaf_slot(
          static_cast<std::size_t>(g_instrumentation_static.leaf_count),
          0
      ),
      local_process_id(process_id),
      process_deadline_ns(process_deadline_ns),
      target_covered_node_count(target_covered_node_count),
      output_buffer(output_buffer_ref) {
    g_GE_mark_state.initialize(
        static_cast<std::uint32_t>(g_instrumentation_static.node_count)
    );
}

generate_run_result generate_evaluate_task::run(
    std::uint64_t time_limit_ns,
    std::uint64_t sync_segment_ns,
    const std::function<void()>& sync_mid_run
) {
    generate_run_result run_result {};
    std::vector<double> generated_input_values(
        static_cast<std::size_t>(g_instrumentation_static.parameter_count),
        0.0
    );
    std::size_t last_sync_segment_index = 0;

    while (run_result.elapsed_ns < time_limit_ns) {
        if (g_instrumentation_runtime.covered_node_count >= target_covered_node_count) {
            return run_result;
        }

        input_generator_instance.next_input(generated_input_values.data());

        const std::uint64_t input_elapsed_ns = run_input(generated_input_values.data());
        run_result.elapsed_ns += input_elapsed_ns;
        generated_count += 1;
        run_result.generated_input_count_delta += 1;

        const std::size_t current_sync_segment_index = static_cast<std::size_t>(run_result.elapsed_ns / sync_segment_ns);
        if (current_sync_segment_index > last_sync_segment_index) {
            sync_mid_run();
            last_sync_segment_index = current_sync_segment_index;
        }

        if (collection_state != collection_phase_state::collecting_shared_scores) {
            continue;
        }

        if (generated_count >= static_cast<std::uint64_t>(k_generate_collection_limit) ||
            (generated_count * 2 > static_cast<std::uint64_t>(k_generate_collection_limit) &&
             shared_generate_state.collection_stop_requested.load(std::memory_order_acquire))) {
            finish_shared_collection_if_collecting();
            run_result.collection_finished_this_round = true;
            return run_result;
        }
    }

    if (collection_state == collection_phase_state::collection_ready) {
        initial_input_priority_state.shrink_uncovered_target_queues_after_collection_if_needed();
    }
    return run_result;
}

collection_phase_state generate_evaluate_task::load_collection_phase_state() const {
    return collection_state;
}

bool generate_evaluate_task::collection_phase_completed() const {
    return collection_state == collection_phase_state::collection_ready;
}

void generate_evaluate_task::update_covered_targets(
    const std::vector<std::uint32_t>& newly_covered_leaf_ids
) {
    initial_input_priority_state.update_covered_targets(newly_covered_leaf_ids);
}

void generate_evaluate_task::consume_pending_top1_changes(
    std::vector<head_changed_target>& out_changes
) {
    initial_input_priority_state.consume_pending_top1_changes(out_changes);
}

bool generate_evaluate_task::pop_best_input(
    std::uint32_t uncovered_leaf_id,
    double* output_input_buffer,
    double& output_score,
    bool& has_next_top1,
    const double*& next_input_values,
    double& next_score
) {
    output_score = 0.0;
    has_next_top1 = false;
    next_input_values = nullptr;
    next_score = 0.0;

    if (!initial_input_priority_state.pop_best_input(
            uncovered_leaf_id,
            output_input_buffer,
            &output_score
        )) {
        return false;
    }

    if (collection_state == collection_phase_state::collecting_shared_scores) {
        const std::uint32_t leaf_slot = g_instrumentation_static.leaf_slot_by_node_id[uncovered_leaf_id];
        std::uint16_t& next_shared_score_index = next_shared_score_index_by_leaf_slot[leaf_slot];
        shared_generate_state.write_score(
            local_process_id,
            leaf_slot,
            next_shared_score_index,
            output_score
        );
        next_shared_score_index = static_cast<std::uint16_t>(next_shared_score_index + 1);
    }

    has_next_top1 = initial_input_priority_state.peek_best_input(
        uncovered_leaf_id,
        next_input_values,
        &next_score
    );
    return true;
}

void generate_evaluate_task::finish_shared_collection_if_collecting() {
    if (collection_state != collection_phase_state::collecting_shared_scores) {
        return;
    }

    const std::vector<std::uint32_t>& current_uncovered_leaf_ids =
        g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids;
    std::vector<std::uint32_t> current_uncovered_leaf_slots;
    current_uncovered_leaf_slots.reserve(current_uncovered_leaf_ids.size());
    const std::size_t target_score_capacity =
        static_cast<std::size_t>(shared_generate_state.total_process_count) *
        static_cast<std::size_t>(k_generate_collection_limit);
    std::vector<double*> output_score_buffers_for_uncovered_leaves;
    output_score_buffers_for_uncovered_leaves.reserve(current_uncovered_leaf_ids.size());
    for (std::uint32_t leaf_id : current_uncovered_leaf_ids) {
        const std::uint32_t leaf_slot = g_instrumentation_static.leaf_slot_by_node_id[leaf_id];
        current_uncovered_leaf_slots.push_back(leaf_slot);
        const std::uint16_t next_shared_score_index = next_shared_score_index_by_leaf_slot[leaf_slot];
        const std::size_t target_offset =
            static_cast<std::size_t>(leaf_slot) * target_score_capacity +
            static_cast<std::size_t>(local_process_id) * static_cast<std::size_t>(k_generate_collection_limit) +
            static_cast<std::size_t>(next_shared_score_index);
        output_score_buffers_for_uncovered_leaves.push_back(
            shared_generate_state.target_score_storage + target_offset
        );
    }

    std::vector<std::size_t> copied_score_counts;
    initial_input_priority_state.copy_uncovered_target_scores(
        output_score_buffers_for_uncovered_leaves,
        copied_score_counts
    );

    for (std::size_t index = 0; index < current_uncovered_leaf_ids.size(); ++index) {
        std::uint16_t& next_shared_score_index = next_shared_score_index_by_leaf_slot[
            g_instrumentation_static.leaf_slot_by_node_id[current_uncovered_leaf_ids[index]]
        ];

        next_shared_score_index = static_cast<std::uint16_t>(
            next_shared_score_index + static_cast<std::uint16_t>(copied_score_counts[index])
        );
    }

    const std::uint16_t local_valid_score_count =
        current_uncovered_leaf_ids.empty()
            ? 0
            : next_shared_score_index_by_leaf_slot[
                  g_instrumentation_static.leaf_slot_by_node_id[current_uncovered_leaf_ids.front()]
              ];
    shared_generate_state.finish_collection_and_sort(
        local_process_id,
        local_valid_score_count,
        current_uncovered_leaf_slots
    );

    collection_state = collection_phase_state::shared_collection_finished_pending_rebuild;
}

void generate_evaluate_task::update_uncovered_target_thresholds(
    const std::vector<double>& leaf_thresholds_by_slot
) {
    assert(
        leaf_thresholds_by_slot.size() == g_instrumentation_static.leaf_node_ids.size()
    );

    initial_input_priority_state.update_uncovered_target_thresholds(
        leaf_thresholds_by_slot
    );
}

void generate_evaluate_task::rebuild_collection_by_thresholds(
    const std::vector<double>& leaf_thresholds_by_slot
) {
    if (collection_state != collection_phase_state::shared_collection_finished_pending_rebuild) {
        return;
    }

    update_uncovered_target_thresholds(leaf_thresholds_by_slot);
    initial_input_priority_state.compact_uncovered_targets_by_thresholds();
    collection_state = collection_phase_state::collection_ready;
}

std::uint64_t generate_evaluate_task::run_input(const double* input_values) {
    const auto begin_time = steady_clock_type::now();
    g_sample_execution_mode = sample_execution_mode::generate_scoring;
    g_function_execution_state.clear();
    g_GE_mark_state.clear();
    __function_under_cover_entry(input_values);
    std::vector<std::uint32_t> scored_leaf_ids;
    std::vector<double> scores;
    for (const marked_node_score& marked_node_score : g_GE_mark_state.marked_node_scores) {
        const std::uint32_t node_id = marked_node_score.node_id;
        for (std::uint32_t leaf_id : g_instrumentation_runtime.uncovered_leaves_by_node[node_id].leaf_ids) {
            scored_leaf_ids.push_back(leaf_id);
            scores.push_back(
                static_cast<double>(g_instrumentation_static.depth_by_node[leaf_id]) -
                marked_node_score.score_to_subtract
            );
        }
    }

    if (!scored_leaf_ids.empty()) {
        double* stored_input_values = initial_input_priority_state.allocate_next_input_buffer();
        std::copy_n(
            input_values,
            static_cast<std::size_t>(g_instrumentation_static.parameter_count),
            stored_input_values
        );
        initial_input_priority_state.push(scored_leaf_ids, scores);
    }

    const auto end_time = steady_clock_type::now();
    const std::uint64_t elapsed_ns = steady_clock_elapsed_ns(begin_time, end_time);
    const std::uint32_t new_global_covered_count = g_coverage_updater->update_new_coverage();
    if (new_global_covered_count > 0) {
        output_buffer.append_inputs_for_coverage(
            effective_input_source::generator,
            new_global_covered_count,
            input_values
        );
    }
    const std::uint64_t end_time_ns = steady_clock_time_point_ns(end_time);
    if (end_time_ns > process_deadline_ns) {
        throw process_deadline_exceeded_error {};
    }
    return elapsed_ns;
}
