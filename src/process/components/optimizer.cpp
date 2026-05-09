#include "process/components/optimizer.h"

#include "instrumentation/function_execution_state.h"
#include "instrumentation/instrumentation_state.h"
#include "instrumentation/insert_module/pen_runtime.h"
#include "process/components/coverage_updater.h"
#include "process/components/optimizer/kernel/basinhopping.h"
#include "process/components/optimizer/kernel/options.h"
#include "task/generate_evaluate/GE_mark_state.h"
#include "utils/seed_generator.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {

using steady_clock = std::chrono::steady_clock;

std::uint64_t load_steady_time_ns() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            steady_clock::now().time_since_epoch()
        ).count()
    );
}

bool contains_leaf_id(
    const std::vector<std::uint32_t>& leaf_ids,
    std::uint32_t leaf_id
) {
    return std::find(leaf_ids.begin(), leaf_ids.end(), leaf_id) != leaf_ids.end();
}

struct optimizer_stop_signal : public std::exception {
    explicit optimizer_stop_signal(bool caused_by_full_coverage)
        : full_coverage(caused_by_full_coverage) {}

    const char* what() const noexcept override {
        return full_coverage ? "optimizer stop: all covered" : "optimizer stop: target covered";
    }

    bool full_coverage = false;
};

struct sample_evaluation_result {
    double objective_score = 0.0;
    bool has_effective_score = false;
    double effective_score = -1.0;
    bool target_covered = false;
    bool has_new_coverage = false;
    bool all_covered = false;
};

sample_evaluation_result evaluate_target_sample(
    void (*function_under_cover_entry)(const double* input_values),
    std::uint32_t target_leaf_id,
    const std::vector<double>& candidate_input,
    std::uint64_t& coverage_update_elapsed_ns
) {
    sample_evaluation_result result {};
    result.objective_score =
        static_cast<double>(g_instrumentation_static.depth_by_node[target_leaf_id]) + 1.0;

    g_sample_execution_mode = sample_execution_mode::target_optimization;
    g_function_execution_state.clear();
    g_GE_mark_state.clear();
    function_under_cover_entry(candidate_input.data());

    result.has_new_coverage = !g_function_execution_state.newly_covered_node_ids.empty();
    result.target_covered = contains_leaf_id(
        g_function_execution_state.newly_covered_leaf_ids,
        target_leaf_id
    );
    if (result.target_covered) {
        result.objective_score = 0.0;
        result.effective_score = 0.0;
        result.has_effective_score = true;
    } else {
        const std::vector<std::uint32_t>& target_ancestors =
            g_instrumentation_static.ancestor_nodes_by_leaf_id[target_leaf_id];
        for (std::uint32_t node_id : target_ancestors) {
            const std::uint32_t marked_position =
                g_GE_mark_state.marked_node_position_by_node_id[node_id];
            if (marked_position >= g_GE_mark_state.marked_node_scores.size()) {
                continue;
            }

            const marked_node_score& candidate_mark =
                g_GE_mark_state.marked_node_scores[marked_position];
            if (candidate_mark.node_id != node_id) {
                continue;
            }

            const double candidate_score =
                static_cast<double>(g_instrumentation_static.depth_by_node[target_leaf_id]) -
                candidate_mark.score_to_subtract;
            if (!result.has_effective_score || candidate_score < result.effective_score) {
                result.effective_score = candidate_score;
                result.objective_score = candidate_score;
                result.has_effective_score = true;
            }
        }
    }

    if (result.has_new_coverage) {
        const auto update_begin_time = steady_clock::now();
        g_coverage_updater->update_new_coverage(load_steady_time_ns());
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
    void (*function_under_cover_entry_ref)(const double* input_values),
    std::size_t parameter_count_in
)
    : function_under_cover_entry(function_under_cover_entry_ref),
      parameter_count(parameter_count_in) {}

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
    double best_effective_score = -1.0;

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
            const sample_evaluation_result sample_result = evaluate_target_sample(
                function_under_cover_entry,
                target_id,
                candidate_input,
                coverage_update_elapsed_ns
            );

            if (sample_result.has_effective_score &&
                (best_effective_score < 0.0 ||
                 sample_result.effective_score < best_effective_score)) {
                best_effective_score = sample_result.effective_score;
            }

            if (sample_result.all_covered) {
                throw optimizer_stop_signal(true);
            }
            if (sample_result.target_covered) {
                throw optimizer_stop_signal(false);
            }

            return sample_result.objective_score;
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
    result.best_score = best_effective_score;
    return result;
}
