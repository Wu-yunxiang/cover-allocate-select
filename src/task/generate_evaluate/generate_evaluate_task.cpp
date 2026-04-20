#include "task/generate_evaluate/generate_evaluate_task.h"
#include "process/components/decision_selector.h"
#include "task/generate_evaluate/generate_evaluate_constants.h"
#include "task/generate_evaluate/GE_function_execution_state.h"

#include <algorithm>
#include <cassert>
#include <chrono>

extern "C" void __function_under_cover_entry(const double* input_values);

generate_evaluate_task::generate_evaluate_task(
    shared_state& shared_ref,
    generate_evaluate_shared_state& shared_generate_state_ref,
    const instrumentation_static_state& instrumentation_static_ref,
    instrumentation_runtime_state& instrumentation_runtime_ref,
    input_generator& input_generator_ref,
    std::uint64_t& generated_count_ref,
    std::uint32_t process_id
)
    : shared(shared_ref),
      shared_generate_state(shared_generate_state_ref),
      instrumentation_static(instrumentation_static_ref),
      instrumentation_runtime(instrumentation_runtime_ref),
      input_generator_instance(input_generator_ref),
      generated_count(generated_count_ref),
      initial_input_priority_state(
          static_cast<std::size_t>(instrumentation_static_ref.parameter_count),
          static_cast<std::uint32_t>(instrumentation_static_ref.leaf_count),
          instrumentation_static_ref.leaf_slot_by_node_id
      ),
      next_shared_score_index_by_leaf_slot(
          static_cast<std::size_t>(instrumentation_static_ref.leaf_count),
          0
      ),
      local_process_id(process_id) {
    g_GE_function_execution_state.initialize(
        static_cast<std::uint32_t>(instrumentation_static_ref.node_count),
        static_cast<std::uint32_t>(instrumentation_static_ref.leaf_count)
    );
}

generate_run_result generate_evaluate_task::run(
    const generate_run_request& request,
    decision_selector& selector,
    bool& need_larger_base_slice
) {
    generate_run_result run_result {};
    const bool first_run_before_entering = !has_entered_run_flag;
    has_entered_run_flag = true;
    const auto should_finalize_collection = [&]() {
        if (collection_phase_completed_flag) {
            return false;
        }

        if (generated_count >= static_cast<std::uint64_t>(k_generate_collection_limit)) {
            return true;
        }

        return generated_count * 2 > static_cast<std::uint64_t>(k_generate_collection_limit) &&
               shared_generate_state.collection_stop_requested.load(std::memory_order_acquire);
    };

    if (should_finalize_collection()) {
        finalize_collection_phase(
            request.uncovered_leaf_ids,
            request.thresholds_for_uncovered_leaves,
            selector
        );
        run_result.end_reason = first_run_before_entering
                                    ? generate_run_end_reason::first_run_collection_finished
                                    : generate_run_end_reason::collection_transition_processed;
        return run_result;
    }
    if (collection_phase_completed_flag) {
        initial_input_priority_state.update_target_thresholds(
            request.uncovered_leaf_ids,
            request.thresholds_for_uncovered_leaves
        );
    }

    std::vector<double> generated_input_values(
        static_cast<std::size_t>(instrumentation_static.parameter_count),
        0.0
    );
    while (run_result.elapsed_ns < request.time_limit_ns) {
        input_generator_instance.next_input(generated_input_values.data());

        const std::uint64_t input_elapsed_ns = run_input(generated_input_values.data(), selector);
        run_result.elapsed_ns += input_elapsed_ns;
        generated_count += 1;
        run_result.generated_input_count_delta += 1;
        if (input_elapsed_ns > request.time_limit_ns) {
            need_larger_base_slice = true;
        }

        if (should_finalize_collection()) {
            finalize_collection_phase(
                request.uncovered_leaf_ids,
                request.thresholds_for_uncovered_leaves,
                selector
            );
            run_result.end_reason = first_run_before_entering
                                        ? generate_run_end_reason::first_run_collection_finished
                                        : generate_run_end_reason::collection_transition_processed;
            return run_result;
        }
    }
    return run_result;
}

bool generate_evaluate_task::has_entered_run() const {
    return has_entered_run_flag;
}

bool generate_evaluate_task::finalize_collection(
    const std::vector<std::uint32_t>& uncovered_leaf_ids,
    const std::vector<double>& thresholds_for_uncovered_leaves,
    decision_selector& selector
) {
    if (collection_phase_completed_flag) {
        return false;
    }

    finalize_collection_phase(uncovered_leaf_ids, thresholds_for_uncovered_leaves, selector);
    return true;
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

    if (!collection_phase_completed_flag) {
        const std::uint32_t leaf_slot = instrumentation_static.leaf_slot_by_node_id[uncovered_leaf_id];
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

void generate_evaluate_task::finalize_collection_phase(
    const std::vector<std::uint32_t>& uncovered_leaf_ids,
    const std::vector<double>& thresholds_for_uncovered_leaves,
    decision_selector& selector
) {
    if (collection_phase_completed_flag) {
        return;
    }

    assert(uncovered_leaf_ids.size() == thresholds_for_uncovered_leaves.size());

    const std::vector<std::uint32_t>& current_uncovered_leaf_ids =
        instrumentation_runtime.uncovered_leaf_ids.leaf_ids;
    std::vector<std::uint32_t> current_uncovered_leaf_slots;
    current_uncovered_leaf_slots.reserve(current_uncovered_leaf_ids.size());
    const std::size_t target_score_capacity =
        static_cast<std::size_t>(shared_generate_state.total_process_count) *
        static_cast<std::size_t>(k_generate_collection_limit);
    std::vector<double*> output_score_buffers_for_uncovered_leaves;
    output_score_buffers_for_uncovered_leaves.reserve(current_uncovered_leaf_ids.size());
    for (std::uint32_t leaf_id : current_uncovered_leaf_ids) {
        const std::uint32_t leaf_slot = instrumentation_static.leaf_slot_by_node_id[leaf_id];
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
    initial_input_priority_state.copy_remaining_scores(
        current_uncovered_leaf_ids,
        output_score_buffers_for_uncovered_leaves,
        copied_score_counts
    );

    for (std::size_t index = 0; index < current_uncovered_leaf_ids.size(); ++index) {
        std::uint16_t& next_shared_score_index = next_shared_score_index_by_leaf_slot[
            instrumentation_static.leaf_slot_by_node_id[current_uncovered_leaf_ids[index]]
        ];

        next_shared_score_index = static_cast<std::uint16_t>(
            next_shared_score_index + static_cast<std::uint16_t>(copied_score_counts[index])
        );
    }

    const std::uint16_t local_valid_score_count =
        current_uncovered_leaf_ids.empty()
            ? 0
            : next_shared_score_index_by_leaf_slot[
                  instrumentation_static.leaf_slot_by_node_id[current_uncovered_leaf_ids.front()]
              ];
    shared_generate_state.finish_collection_and_sort(
        local_process_id,
        local_valid_score_count,
        current_uncovered_leaf_slots
    );

    std::vector<std::uint32_t> current_uncovered_leaf_ids_for_compact;
    std::vector<double> current_thresholds_for_uncovered_leaves;
    current_uncovered_leaf_ids_for_compact.reserve(current_uncovered_leaf_ids.size());
    current_thresholds_for_uncovered_leaves.reserve(current_uncovered_leaf_ids.size());
    for (std::size_t index = 0; index < uncovered_leaf_ids.size(); ++index) {
        const std::uint32_t leaf_id = uncovered_leaf_ids[index];
        if (instrumentation_runtime.uncovered_leaf_ids.leaf_position_by_node_id[leaf_id] ==
            k_invalid_node_id) {
            continue;
        }

        current_uncovered_leaf_ids_for_compact.push_back(leaf_id);
        current_thresholds_for_uncovered_leaves.push_back(thresholds_for_uncovered_leaves[index]);
    }

    initial_input_priority_state.compact_uncovered_targets_by_thresholds(
        current_uncovered_leaf_ids_for_compact,
        current_thresholds_for_uncovered_leaves
    );
    std::vector<head_changed_target> head_changed_targets;
    head_changed_targets.reserve(current_uncovered_leaf_ids_for_compact.size());
    for (std::uint32_t leaf_id : current_uncovered_leaf_ids_for_compact) {
        const double* top1_input_values = nullptr;
        double top1_score = 0.0;
        if (!initial_input_priority_state.peek_best_input(leaf_id, top1_input_values, &top1_score)) {
            head_changed_targets.push_back(
                head_changed_target {
                    leaf_id,
                    0.0,
                    nullptr
                }
            );
        }
    }
    if (!head_changed_targets.empty()) {
        selector.update_top1_batch(head_changed_targets);
    }
    collection_phase_completed_flag = true;
}

std::uint64_t generate_evaluate_task::run_input(
    const double* input_values,
    decision_selector& selector
) {
    auto sync_newly_covered_leaf_ids = [&]() {
        const std::uint64_t covered_leaf_count = shared.load_covered_leaf_count();
        if (covered_leaf_count <= last_seen_covered_leaf_count) {
            return;
        }

        std::vector<std::uint32_t> newly_covered_leaf_ids;
        shared.load_newly_covered_leaf_ids_since(last_seen_covered_leaf_count, newly_covered_leaf_ids);
        instrumentation_runtime.erase_covered_leaves(newly_covered_leaf_ids, instrumentation_static);
        initial_input_priority_state.update_covered_targets(newly_covered_leaf_ids);
        last_seen_covered_leaf_count += static_cast<std::uint64_t>(newly_covered_leaf_ids.size());
    };
    sync_newly_covered_leaf_ids();

    const auto core_begin_time = std::chrono::steady_clock::now();
    g_GE_function_execution_state.clear();
    __function_under_cover_entry(input_values);

    std::vector<std::uint32_t> scored_leaf_ids;
    std::vector<double> scores;
    for (const marked_node_score& marked_node_score :
         g_GE_function_execution_state.marked_node_scores) {
        const std::uint32_t node_id = marked_node_score.node_id;
        for (std::uint32_t leaf_id : instrumentation_runtime.uncovered_leaves_by_node[node_id].leaf_ids) {
            scored_leaf_ids.push_back(leaf_id);
            scores.push_back(
                static_cast<double>(instrumentation_static.depth_by_node[leaf_id]) + 1.0 -
                marked_node_score.score_to_subtract
            );
        }
    }

    const auto core_end_time = std::chrono::steady_clock::now();
    std::uint64_t elapsed_ns = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            core_end_time - core_begin_time
        ).count()
    );
    if (!g_GE_function_execution_state.newly_covered_leaf_ids.empty()) {
        const std::uint64_t now_ns = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                core_end_time.time_since_epoch()
            ).count()
        );
        shared.mark_covered_all_and_append_leaf(
            g_GE_function_execution_state.newly_covered_node_ids,
            g_GE_function_execution_state.newly_covered_leaf_ids,
            now_ns
        );
    }

    if (!scored_leaf_ids.empty()) {
        const auto push_begin_time = std::chrono::steady_clock::now();
        double* stored_input_values = initial_input_priority_state.allocate_next_input_buffer();
        std::copy_n(
            input_values,
            static_cast<std::size_t>(instrumentation_static.parameter_count),
            stored_input_values
        );
        std::vector<head_changed_target> head_changed_targets;
        initial_input_priority_state.push(scored_leaf_ids, scores, head_changed_targets);
        if (!head_changed_targets.empty()) {
            selector.update_top1_batch(head_changed_targets);
        }
        const auto push_end_time = std::chrono::steady_clock::now();
        elapsed_ns += static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                push_end_time - push_begin_time
            ).count()
        );
    }

    return elapsed_ns;
}
