#include "task/generate_evaluate/generate_evaluate_task.h"

#include "instrumentation/instrumentation_state.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>

generate_evaluate_task::generate_evaluate_task(
    input_generator& input_generator_ref,
    generate_evaluate_shared_state& shared_generate_state_ref,
    const instrumentation_static_state& instrumentation_static_ref,
    std::uint32_t process_id
)
    : random_input_generator(input_generator_ref),
      shared_generate_state(shared_generate_state_ref),
      instrumentation_static(instrumentation_static_ref),
      local_process_id(process_id) {
    initialize_local_subsystem();
}

generate_run_result generate_evaluate_task::run(std::uint64_t time_limit_ns, double threshold) {
    generate_run_result run_result {};
    const auto start_time = std::chrono::steady_clock::now();
    const auto deadline = start_time + std::chrono::nanoseconds(time_limit_ns);

    if (collection_finished_local && threshold == k_invalid_threshold) {
        run_result.end_reason = generate_run_end_reason::collection_stop;
        run_result.elapsed_ns = k_invalid_elapsed_ns;
        return run_result;
    }

    apply_threshold_filter_if_needed(threshold);

    while (std::chrono::steady_clock::now() < deadline) {
        if (!collection_finished_local && should_stop_collection_before_generate()) {
            complete_collection_phase_once();
            run_result.end_reason = generate_run_end_reason::collection_stop;
            break;
        }

        random_input_generator.next_input(
            initial_inputs.generated_input_buffer.data(),
            initial_inputs.generated_input_buffer.size()
        );

        if (!collection_finished_local) {
            collected_input_generation_count += 1;
        }
        run_result.generated_input_count_delta += 1;

        if (g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids.empty()) {
            continue;
        }

        const std::uint32_t active_leaf_slot =
            leaf_slot_for_leaf_id(g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids.front());
        const std::uint32_t active_input_slot =
            initial_inputs.priority_by_leaf_slot[active_leaf_slot].allocate_input_slot();
        std::copy(
            initial_inputs.generated_input_buffer.begin(),
            initial_inputs.generated_input_buffer.end(),
            initial_inputs.priority_by_leaf_slot[active_leaf_slot].input_values_mutable(active_input_slot)
        );

        for (std::uint32_t leaf_id : g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids) {
            const std::uint32_t current_leaf_slot = leaf_slot_for_leaf_id(leaf_id);
            const double score = compute_placeholder_score(leaf_id, initial_inputs.generated_input_buffer.data());

            if (!collection_finished_local) {
                maybe_record_local_sample(current_leaf_slot, score);
                initial_inputs.priority_by_leaf_slot[current_leaf_slot].push(score);
                continue;
            }

            if (score <= threshold) {
                initial_inputs.priority_by_leaf_slot[current_leaf_slot].push(score);
            }
        }

        if (!collection_finished_local && should_stop_collection_before_generate()) {
            complete_collection_phase_once();
            run_result.end_reason = generate_run_end_reason::collection_stop;
            break;
        }
    }

    if (run_result.end_reason == generate_run_end_reason::budget_exhausted) {
        completed_generate_round_count += 1;
    }

    if (run_result.end_reason == generate_run_end_reason::collection_stop &&
        completed_generate_round_count == 0) {
        run_result.elapsed_ns = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start_time).count()
        );
    } else {
        run_result.elapsed_ns = k_invalid_elapsed_ns;
    }

    return run_result;
}

bool generate_evaluate_task::pop_best_input(
    std::uint32_t leaf_id,
    double* output_input_buffer,
    double* output_score
) {
    single_target_initial_input_priority& priority =
        initial_inputs.priority_by_leaf_slot[leaf_slot_for_leaf_id(leaf_id)];
    if (priority.size() == 0) {
        return false;
    }

    const initial_input_candidate popped_candidate = priority.pop_best();
    const double* input_values = priority.input_values(popped_candidate.input_slot);
    std::copy(
        input_values,
        input_values + static_cast<std::ptrdiff_t>(initial_inputs.generated_input_buffer.size()),
        output_input_buffer
    );
    const double popped_score = popped_candidate.score;

    if (output_score != nullptr) {
        *output_score = popped_score;
    }

    if (!collection_finished_local) {
        publish_consumed_score(leaf_slot_for_leaf_id(leaf_id), popped_score);
    }
    return true;
}

void generate_evaluate_task::set_experiment_mode(bool enabled) {
    experiment_mode_enabled = enabled;
}

std::size_t generate_evaluate_task::sample_offset(std::uint32_t leaf_slot, std::uint16_t sample_index) const {
    return static_cast<std::size_t>(leaf_slot) * static_cast<std::size_t>(k_generate_collection_limit) + sample_index;
}

std::uint32_t generate_evaluate_task::leaf_slot_for_leaf_id(std::uint32_t leaf_id) const {
    assert(static_cast<std::size_t>(leaf_id) < instrumentation_static.leaf_slot_by_node_id.size());
    return instrumentation_static.leaf_slot_by_node_id[leaf_id];
}

void generate_evaluate_task::initialize_local_subsystem() {
    const std::size_t leaf_count = static_cast<std::size_t>(instrumentation_static.leaf_count);
    const std::size_t parameter_count = static_cast<std::size_t>(instrumentation_static.parameter_count);

    initial_inputs.priority_by_leaf_slot.clear();
    initial_inputs.priority_by_leaf_slot.reserve(leaf_count);
    initial_inputs.shared_input_storage.input_reference_counts.clear();
    initial_inputs.shared_input_storage.input_values_storage.clear();
    initial_inputs.shared_input_storage.free_input_slots.clear();
    initial_inputs.shared_input_storage.active_input_slot = UINT32_MAX;
    initial_inputs.shared_input_storage.input_reference_counts.reserve(k_generate_collection_limit);
    initial_inputs.shared_input_storage.input_values_storage.reserve(
        static_cast<std::size_t>(k_generate_collection_limit) * parameter_count
    );
    for (std::size_t leaf_slot = 0; leaf_slot < leaf_count; ++leaf_slot) {
        initial_inputs.priority_by_leaf_slot.emplace_back(initial_inputs.shared_input_storage, parameter_count);
    }

    initial_inputs.local_sample_score_storage.resize(
        leaf_count * static_cast<std::size_t>(k_generate_collection_limit),
        0.0
    );
    initial_inputs.local_sample_count_by_leaf_slot.assign(leaf_count, 0);
    initial_inputs.shared_written_score_count_by_leaf_slot.assign(leaf_count, 0);
    initial_inputs.generated_input_buffer.resize(parameter_count, 0.0);
}

void generate_evaluate_task::complete_collection_phase_once() {
    if (collection_phase_completed) {
        collection_finished_local = true;
        return;
    }

    publish_remaining_heap_scores();
    collection_finished_local = true;
    collection_phase_completed = true;
    shared_generate_state.finish_collection_and_sort(
        local_process_id,
        final_valid_score_count_for_active_targets()
    );
}

bool generate_evaluate_task::should_stop_collection_before_generate() const {
    if (collected_input_generation_count >= k_generate_collection_limit) {
        return true;
    }

    return shared_generate_state.collection_stop_requested.load(std::memory_order_acquire);
}

void generate_evaluate_task::apply_threshold_filter_if_needed(double threshold) {
    if (!collection_finished_local || threshold == k_invalid_threshold) {
        return;
    }

    if (!threshold_filter_applied || threshold < active_threshold) {
        for (std::uint32_t leaf_slot = 0; leaf_slot < instrumentation_static.leaf_count; ++leaf_slot) {
            initial_inputs.priority_by_leaf_slot[leaf_slot].compact_by_threshold(threshold);
        }
        active_threshold = threshold;
        threshold_filter_applied = true;
    }
}

void generate_evaluate_task::maybe_record_local_sample(std::uint32_t leaf_slot, double score) {
    std::uint16_t& current_sample_count = initial_inputs.local_sample_count_by_leaf_slot[leaf_slot];
    if (current_sample_count >= k_generate_collection_limit) {
        return;
    }

    initial_inputs.local_sample_score_storage[sample_offset(leaf_slot, current_sample_count)] = score;
    current_sample_count += 1;
}

void generate_evaluate_task::publish_consumed_score(std::uint32_t leaf_slot, double score) {
    std::uint16_t& written_score_count = initial_inputs.shared_written_score_count_by_leaf_slot[leaf_slot];
    assert(written_score_count < k_generate_collection_limit);
    shared_generate_state.write_score(local_process_id, leaf_slot, written_score_count, score);
    written_score_count += 1;
}

void generate_evaluate_task::publish_remaining_heap_scores() {
    std::vector<double> remaining_score_buffer;
    remaining_score_buffer.resize(k_generate_collection_limit, 0.0);

    for (std::uint32_t leaf_slot = 0; leaf_slot < instrumentation_static.leaf_count; ++leaf_slot) {
        std::uint16_t& written_score_count = initial_inputs.shared_written_score_count_by_leaf_slot[leaf_slot];
        const std::uint16_t remaining_capacity = static_cast<std::uint16_t>(k_generate_collection_limit - written_score_count);
        const std::uint16_t copied_remaining_score_count =
            initial_inputs.priority_by_leaf_slot[leaf_slot].copy_remaining_scores(remaining_score_buffer.data(), remaining_capacity);
        shared_generate_state.write_remaining_scores(
            local_process_id,
            leaf_slot,
            written_score_count,
            remaining_score_buffer.data(),
            copied_remaining_score_count
        );
        written_score_count = static_cast<std::uint16_t>(written_score_count + copied_remaining_score_count);
    }
}

std::uint16_t generate_evaluate_task::final_valid_score_count_for_active_targets() const {
    for (std::uint32_t uncovered_leaf_id : g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids) {
        const std::uint32_t uncovered_leaf_slot = leaf_slot_for_leaf_id(uncovered_leaf_id);
        return initial_inputs.shared_written_score_count_by_leaf_slot[uncovered_leaf_slot];
    }

    return 0;
}

double generate_evaluate_task::compute_placeholder_score(std::uint32_t leaf_id, const double* input_values) const {
    if (initial_inputs.generated_input_buffer.empty()) {
        return static_cast<double>(leaf_id % 4);
    }

    double weighted_input_sum = 0.0;
    for (std::size_t parameter_index = 0; parameter_index < initial_inputs.generated_input_buffer.size(); ++parameter_index) {
        weighted_input_sum += std::fabs(input_values[parameter_index]) * static_cast<double>(parameter_index + 1);
    }

    const double normalized_value =
        weighted_input_sum / static_cast<double>(initial_inputs.generated_input_buffer.size() + 1);
    const double raw_score = std::fmod(normalized_value + static_cast<double>(leaf_id % 17), 4.0);
    const double unsatisfied_count = std::floor(raw_score);
    const double distance = raw_score - unsatisfied_count;
    return unsatisfied_count + distance / (distance + 1.0);
}
