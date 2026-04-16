#include "task/generate_evaluate/generate_evaluate_task.h"
#include "task/generate_evaluate/generate_evaluate_constants.h"

#include <cassert>
#include <chrono>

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
      local_process_id(process_id) {}

generate_run_result generate_evaluate_task::run(const generate_run_request& request) {
    generate_run_result run_result {};

    const bool finalize_collection_requested =
        request.signal == generate_run_signal::experiment_first_triggered ||
        request.signal == generate_run_signal::finalize_collection_requested;
    if (finalize_collection_requested && !collection_phase_completed_flag) {
        finalize_collection_phase(
            request.uncovered_leaf_ids,
            request.thresholds_for_uncovered_leaves
        );
        run_result.end_reason = generate_run_end_reason::collection_transition_processed;
        return run_result;
    }

    if (!collection_phase_completed_flag &&
        (instrumentation_runtime.uncovered_leaf_ids.leaf_ids.empty() ||
         generated_count >= static_cast<std::uint64_t>(k_generate_collection_limit) ||
         shared_generate_state.collection_stop_requested.load(std::memory_order_acquire))) {
        finalize_collection_phase(
            request.uncovered_leaf_ids,
            request.thresholds_for_uncovered_leaves
        );
        run_result.end_reason = generate_run_end_reason::collection_transition_processed;
        return run_result;
    }

    if (collection_phase_completed_flag) {
        assert(request.uncovered_leaf_ids.size() == request.thresholds_for_uncovered_leaves.size());

        std::vector<std::uint32_t> current_uncovered_leaf_ids;
        std::vector<double> current_thresholds_for_uncovered_leaves;
        current_uncovered_leaf_ids.reserve(instrumentation_runtime.uncovered_leaf_ids.leaf_ids.size());
        current_thresholds_for_uncovered_leaves.reserve(instrumentation_runtime.uncovered_leaf_ids.leaf_ids.size());
        for (std::size_t index = 0; index < request.uncovered_leaf_ids.size(); ++index) {
            const std::uint32_t leaf_id = request.uncovered_leaf_ids[index];
            if (instrumentation_runtime.uncovered_leaf_ids.leaf_position_by_node_id[leaf_id] ==
                k_invalid_node_id) {
                continue;
            }

            current_uncovered_leaf_ids.push_back(leaf_id);
            current_thresholds_for_uncovered_leaves.push_back(request.thresholds_for_uncovered_leaves[index]);
        }

        initial_input_priority_state.update_target_thresholds(
            current_uncovered_leaf_ids,
            current_thresholds_for_uncovered_leaves
        );
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::nanoseconds(request.time_limit_ns);
    std::vector<double> generated_input_values(
        static_cast<std::size_t>(instrumentation_static.parameter_count),
        0.0
    );
    while (std::chrono::steady_clock::now() < deadline) {
        if (!collection_phase_completed_flag &&
            (instrumentation_runtime.uncovered_leaf_ids.leaf_ids.empty() ||
             generated_count >= static_cast<std::uint64_t>(k_generate_collection_limit) ||
             shared_generate_state.collection_stop_requested.load(std::memory_order_acquire))) {
            finalize_collection_phase(
                request.uncovered_leaf_ids,
                request.thresholds_for_uncovered_leaves
            );
            run_result.end_reason = generate_run_end_reason::collection_transition_processed;
            return run_result;
        }

        if (instrumentation_runtime.uncovered_leaf_ids.leaf_ids.empty()) {
            return run_result;
        }

        input_generator_instance.next_input(generated_input_values.data());

        const std::uint64_t core_elapsed_ns = run_input(generated_input_values.data());
        run_result.core_elapsed_ns += core_elapsed_ns;
        generated_count += 1;
        run_result.generated_input_count_delta += 1;
        if (core_elapsed_ns > request.time_limit_ns) {
            run_result.end_reason = generate_run_end_reason::need_larger_base_slice;
            return run_result;
        }

        if (!collection_phase_completed_flag &&
            (generated_count >= static_cast<std::uint64_t>(k_generate_collection_limit) ||
             shared_generate_state.collection_stop_requested.load(std::memory_order_acquire))) {
            finalize_collection_phase(
                request.uncovered_leaf_ids,
                request.thresholds_for_uncovered_leaves
            );
            run_result.end_reason = generate_run_end_reason::collection_transition_processed;
            return run_result;
        }
    }

    return run_result;
}

bool generate_evaluate_task::pop_best_input(
    std::uint32_t uncovered_leaf_id,
    double* output_input_buffer
) {
    double popped_score = 0.0;
    if (!initial_input_priority_state.pop_best_input(
            uncovered_leaf_id,
            output_input_buffer,
            &popped_score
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
            popped_score
        );
        next_shared_score_index = static_cast<std::uint16_t>(next_shared_score_index + 1);
    }
    return true;
}

void generate_evaluate_task::finalize_collection_phase(
    const std::vector<std::uint32_t>& uncovered_leaf_ids,
    const std::vector<double>& thresholds_for_uncovered_leaves
) {
    if (collection_phase_completed_flag) {
        return;
    }

    assert(uncovered_leaf_ids.size() == thresholds_for_uncovered_leaves.size());

    const std::vector<std::uint32_t>& current_uncovered_leaf_ids =
        instrumentation_runtime.uncovered_leaf_ids.leaf_ids;
    const std::size_t target_score_capacity =
        static_cast<std::size_t>(shared_generate_state.total_process_count) *
        static_cast<std::size_t>(k_generate_collection_limit);
    std::vector<double*> output_score_buffers_for_uncovered_leaves;
    output_score_buffers_for_uncovered_leaves.reserve(current_uncovered_leaf_ids.size());
    for (std::uint32_t leaf_id : current_uncovered_leaf_ids) {
        const std::uint32_t leaf_slot = instrumentation_static.leaf_slot_by_node_id[leaf_id];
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
    shared_generate_state.finish_collection_and_sort(local_process_id, local_valid_score_count);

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
    collection_phase_completed_flag = true;
}

std::uint64_t generate_evaluate_task::run_input(const double* input_values) {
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

    const std::vector<std::uint32_t> scored_uncovered_leaf_ids =
        instrumentation_runtime.uncovered_leaf_ids.leaf_ids;
    if (scored_uncovered_leaf_ids.empty()) {
        return 0;
    }

    std::vector<std::uint32_t> newly_covered_leaf_ids;
    std::vector<double> scores;

    const auto core_begin = std::chrono::steady_clock::now();

    (void)input_values;
    // TODO: 在这里接入插桩后的待测函数执行。
    // 目标流程是：
    // 1. 运行待测函数并得到本次实际路径上的岔路节点与对应记录；
    // 2. 基于 instrumentation_runtime.uncovered_leaves_by_node 统计需要打分的未覆盖叶节点；
    // 3. 对每个叶节点计算 unsatisfied + distance；
    // 4. 把本次新增覆盖叶节点写入 newly_covered_leaf_ids。
    newly_covered_leaf_ids.clear();
    scores.assign(scored_uncovered_leaf_ids.size(), 0.0);

    const auto core_end = std::chrono::steady_clock::now();
    const std::uint64_t core_elapsed_ns = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(core_end - core_begin).count()
    );

    if (!newly_covered_leaf_ids.empty()) {
        const std::uint64_t now_ns = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()
            ).count()
        );
        shared.mark_covered_all_and_append_leaf(
            newly_covered_leaf_ids,
            newly_covered_leaf_ids,
            now_ns
        );
        sync_newly_covered_leaf_ids();

        std::vector<std::uint32_t> still_uncovered_leaf_ids;
        std::vector<double> still_uncovered_scores;
        still_uncovered_leaf_ids.reserve(scored_uncovered_leaf_ids.size());
        still_uncovered_scores.reserve(scores.size());
        for (std::size_t index = 0; index < scored_uncovered_leaf_ids.size(); ++index) {
            const std::uint32_t leaf_id = scored_uncovered_leaf_ids[index];
            if (instrumentation_runtime.uncovered_leaf_ids.leaf_position_by_node_id[leaf_id] ==
                k_invalid_node_id) {
                continue;
            }

            still_uncovered_leaf_ids.push_back(leaf_id);
            still_uncovered_scores.push_back(scores[index]);
        }

        if (!still_uncovered_leaf_ids.empty()) {
            double* stored_input_values = initial_input_priority_state.allocate_next_input_buffer();
            std::copy_n(
                input_values,
                static_cast<std::size_t>(instrumentation_static.parameter_count),
                stored_input_values
            );
            initial_input_priority_state.push(still_uncovered_leaf_ids, still_uncovered_scores);
        }
        return core_elapsed_ns;
    }

    double* stored_input_values = initial_input_priority_state.allocate_next_input_buffer();
    std::copy_n(
        input_values,
        static_cast<std::size_t>(instrumentation_static.parameter_count),
        stored_input_values
    );
    initial_input_priority_state.push(scored_uncovered_leaf_ids, scores);
    return core_elapsed_ns;
}
