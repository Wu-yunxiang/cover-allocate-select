#include "process/components/optimizer/optimizer.h"

#include "instrumentation/function_execution_state.h"
#include "instrumentation/instrumentation_state.h"
#include "instrumentation/insert_module/pen_runtime.h"
#include "process/components/coverage_updater.h"
#include "process/components/optimizer/kernel/basinhopping.h"
#include "process/components/optimizer/kernel/options.h"
#include "utils/seed_generator.h"

#include <chrono>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

extern "C" void __function_under_cover_entry(const double* input_values);

namespace {

using steady_clock = std::chrono::steady_clock;

struct optimizer_stop_signal : public std::exception {
    const char* what() const noexcept override {
        return "optimizer stop";
    }
};

struct sample_evaluation_result {
    double score = 0.0;
    bool target_covered = false;
    bool has_new_coverage = false;
    bool all_covered = false;
};

sample_evaluation_result evaluate_target_sample(
    std::uint32_t target_leaf_id,
    const std::vector<double>& candidate_input,
    std::uint64_t& coverage_update_elapsed_ns,
    process_output_buffer& output_buffer,
    effective_input_source source
) {
    sample_evaluation_result result {};
    result.score =
        static_cast<double>(g_instrumentation_static.depth_by_node[target_leaf_id]) + 1.0;

    g_sample_execution_mode = sample_execution_mode::target_optimization;
    g_function_execution_state.clear();
    initialize_target_sample_state(target_leaf_id);
    __function_under_cover_entry(candidate_input.data());

    result.has_new_coverage = !g_function_execution_state.newly_covered_node_ids.empty();
    result.target_covered = g_target_sample_state.target_covered;
    if (result.target_covered) {
        result.score = 0.0;
    } else {
        result.score = compute_current_target_score();
    }

    if (result.has_new_coverage) {
        const auto update_begin_time = steady_clock::now();
        const std::uint32_t new_global_covered_count =
            g_coverage_updater->update_new_coverage();
        if (new_global_covered_count > 0) {
            output_buffer.append_inputs_for_coverage(
                source,
                new_global_covered_count,
                candidate_input.data()
            );
        }
        const auto update_end_time = steady_clock::now();
        coverage_update_elapsed_ns += static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                update_end_time - update_begin_time
            ).count()
        );
        result.all_covered = g_instrumentation_runtime.uncovered_leaf_ids.leaf_ids.empty();
    }

    return result;
}

}  // namespace

optimizer::optimizer(
    std::size_t parameter_count_in,
    process_output_buffer& output_buffer_ref
)
    : parameter_count(parameter_count_in),
      output_buffer(output_buffer_ref) {}

optimization_result optimizer::run(
    std::uint32_t target_id,
    const double* input_values
) {
    if (!engine_initialized) {
        engine.seed(g_seed_generator->next_seed());
        engine_initialized = true;
    }

    optimization_result result {};
    const auto run_begin_time = steady_clock::now();
    std::uint64_t coverage_update_elapsed_ns = 0;
    double best_score = -1.0;
    std::size_t objective_call_count = 0;

    optimizer_kernel::optimizer_options default_options =
        optimizer_kernel::make_default_optimizer_options(parameter_count);
    const optimizer_kernel::optimizer_options& options =
        optimizer_kernel::g_optimizer_options != nullptr
            ? *optimizer_kernel::g_optimizer_options
            : default_options;

    std::vector<double> start_point(
        input_values,
        input_values + parameter_count
    );

    const optimizer_kernel::objective_function objective =
        [&](const std::vector<double>& candidate_input) {
            objective_call_count += 1;
            const sample_evaluation_result sample_result = evaluate_target_sample(
                target_id,
                candidate_input,
                coverage_update_elapsed_ns,
                output_buffer,
                objective_call_count == 1
                    ? effective_input_source::generator
                    : effective_input_source::optimizer
            );

            if (best_score < 0.0 || sample_result.score < best_score) {
                best_score = sample_result.score;
            }

            if (sample_result.all_covered) {
                throw optimizer_stop_signal {};
            }
            if (sample_result.target_covered) {
                throw optimizer_stop_signal {};
            }

            return sample_result.score;
        };

    try {
        const optimizer_kernel::basinhopping_result kernel_result =
            optimizer_kernel::minimize_with_basinhopping(
                objective,
                start_point,
                engine,
                options
            );
        (void)kernel_result;
    } catch (const optimizer_stop_signal&) {
        result.succeeded = true;
    }

    const auto run_end_time = steady_clock::now();
    const std::uint64_t total_elapsed_ns = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            run_end_time - run_begin_time
        ).count()
    );
    result.elapsed_ns = total_elapsed_ns > coverage_update_elapsed_ns
                            ? total_elapsed_ns - coverage_update_elapsed_ns
                            : 0;
    result.best_score = best_score;
    return result;
}
