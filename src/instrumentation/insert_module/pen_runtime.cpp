#include "instrumentation/insert_module/pen_runtime.h"

#include "instrumentation/function_execution_state.h"
#include "instrumentation/instrumentation_state.h"
#include "instrumentation/insert_module/cmp_encoding.h"
#include "task/generate_evaluate/GE_mark_state.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace {

constexpr double k_branch_distance_epsilon = 1e-10;
constexpr double k_cannot_cmp_penalty = 1e6;

double clamp_non_negative(double value) {
    return value < 0.0 ? 0.0 : value;
}

double compute_distance(
    double lhs,
    double rhs,
    std::uint32_t cmp_id,
    bool is_int,
    bool taken_true
) {
    const bool target_true = !taken_true;
    if (is_int) {
        switch (cmp_id) {
        case cmp_encoding::kIcmpEq:
            return target_true ? std::abs(lhs - rhs) : k_branch_distance_epsilon;

        case cmp_encoding::kIcmpNe:
            return target_true ? k_branch_distance_epsilon : std::abs(lhs - rhs);

        case cmp_encoding::kIcmpSlt:
        case cmp_encoding::kIcmpUlt:
            return target_true
                       ? clamp_non_negative(lhs - rhs + k_branch_distance_epsilon)
                       : clamp_non_negative(rhs - lhs);

        case cmp_encoding::kIcmpSle:
        case cmp_encoding::kIcmpUle:
            return target_true
                       ? clamp_non_negative(lhs - rhs)
                       : clamp_non_negative(rhs - lhs + k_branch_distance_epsilon);

        case cmp_encoding::kIcmpSgt:
        case cmp_encoding::kIcmpUgt:
            return target_true
                       ? clamp_non_negative(rhs - lhs + k_branch_distance_epsilon)
                       : clamp_non_negative(lhs - rhs);

        case cmp_encoding::kIcmpSge:
        case cmp_encoding::kIcmpUge:
            return target_true
                       ? clamp_non_negative(rhs - lhs)
                       : clamp_non_negative(lhs - rhs + k_branch_distance_epsilon);

        default:
            return k_cannot_cmp_penalty;
        }
    }

    const bool has_nan = std::isnan(lhs) || std::isnan(rhs);
    const bool has_inf = std::isinf(lhs) || std::isinf(rhs);
    if ((has_nan || has_inf) &&
        cmp_id != cmp_encoding::kFcmpOrd &&
        cmp_id != cmp_encoding::kFcmpUno) {
        return k_cannot_cmp_penalty;
    }

    switch (cmp_id) {
    case cmp_encoding::kFcmpOeq:
    case cmp_encoding::kFcmpUeq:
        return target_true ? std::abs(lhs - rhs) : k_branch_distance_epsilon;

    case cmp_encoding::kFcmpOne:
    case cmp_encoding::kFcmpUne:
        return target_true ? k_branch_distance_epsilon : std::abs(lhs - rhs);

    case cmp_encoding::kFcmpOlt:
    case cmp_encoding::kFcmpUlt:
        return target_true
                   ? clamp_non_negative(lhs - rhs + k_branch_distance_epsilon)
                   : clamp_non_negative(rhs - lhs);

    case cmp_encoding::kFcmpOle:
    case cmp_encoding::kFcmpUle:
        return target_true
                   ? clamp_non_negative(lhs - rhs)
                   : clamp_non_negative(rhs - lhs + k_branch_distance_epsilon);

    case cmp_encoding::kFcmpOgt:
    case cmp_encoding::kFcmpUgt:
        return target_true
                   ? clamp_non_negative(rhs - lhs + k_branch_distance_epsilon)
                   : clamp_non_negative(lhs - rhs);

    case cmp_encoding::kFcmpOge:
    case cmp_encoding::kFcmpUge:
        return target_true
                   ? clamp_non_negative(rhs - lhs)
                   : clamp_non_negative(lhs - rhs + k_branch_distance_epsilon);

    case cmp_encoding::kFcmpOrd:
    case cmp_encoding::kFcmpUno:
        return k_cannot_cmp_penalty;

    case cmp_encoding::kFcmpFalse:
        return target_true ? k_cannot_cmp_penalty : 0.0;

    case cmp_encoding::kFcmpTrue:
        return target_true ? 0.0 : k_cannot_cmp_penalty;

    default:
        return k_cannot_cmp_penalty;
    }
}

}  // namespace

sample_execution_mode g_sample_execution_mode =
    sample_execution_mode::generate_scoring;
target_sample_state g_target_sample_state {};

void initialize_target_sample_state(std::uint32_t target_leaf_id) {
    g_target_sample_state.target_leaf_id = target_leaf_id;
    g_target_sample_state.target_covered = false;
    g_target_sample_state.has_candidate_to_compute = false;
    g_target_sample_state.distance_computed = false;
}

double compute_current_target_score(
    std::uint32_t& out_depth_gap,
    double& out_raw_distance
) {
    if (!g_target_sample_state.distance_computed) {
        const state_for_distance_compute& distance_compute_input =
            g_target_sample_state.cached_distance_compute_state;
        g_target_sample_state.computed_distance = compute_distance(
            distance_compute_input.lhs,
            distance_compute_input.rhs,
            distance_compute_input.cmp_id,
            distance_compute_input.is_int,
            distance_compute_input.taken_true
        );
        g_target_sample_state.distance_computed = true;
    }

    const double target_depth =
        static_cast<double>(g_instrumentation_static.depth_by_node[g_target_sample_state.target_leaf_id]);
    out_raw_distance = g_target_sample_state.computed_distance;
    out_depth_gap = static_cast<std::uint32_t>(
        target_depth - static_cast<double>(g_target_sample_state.max_satisfied_depth));
    return static_cast<double>(out_depth_gap) +
           out_raw_distance / (1.0 + out_raw_distance);
}

extern "C" void __pen(
    double lhs,
    double rhs,
    std::uint32_t br_id,
    std::uint32_t cmp_id,
    bool is_int,
    bool taken_true
) {
    const std::uint32_t branch_count = g_instrumentation_static.branch_count;
    const std::uint32_t taken_exit_id = taken_true ? br_id : br_id + branch_count;

    if (g_instrumentation_runtime.covered_node_flags[taken_exit_id] == 0 &&
        g_function_execution_state.newly_covered_node_flags[taken_exit_id] == 0) {
        g_function_execution_state.record_newly_covered_node(taken_exit_id);
        if (g_instrumentation_static.is_leaf_node[taken_exit_id]) {
            g_function_execution_state.record_newly_covered_leaf(taken_exit_id);
            if (g_sample_execution_mode == sample_execution_mode::target_optimization &&
                taken_exit_id == g_target_sample_state.target_leaf_id) {
                g_target_sample_state.target_covered = true;
                return;
            }
        }
    }
    switch (g_sample_execution_mode) {
        case sample_execution_mode::generate_scoring: {
            if (g_GE_mark_state.visited_node_flags[taken_exit_id] == 0) {
                g_GE_mark_state.visited_node_flags[taken_exit_id] = 1;
                g_GE_mark_state.visited_node_ids.push_back(taken_exit_id);
            }
            if (g_GE_mark_state.marked_node_position_by_node_id[taken_exit_id] !=
                k_invalid_marked_node_position) {
                g_GE_mark_state.erase_marked_node(taken_exit_id);
            }
            const std::uint32_t alternate_exit_id = taken_true ? br_id + branch_count : br_id;
            if (g_GE_mark_state.visited_node_flags[alternate_exit_id] != 0) {
                break;
            }
            const double branch_distance = compute_distance(
                lhs,
                rhs,
                cmp_id,
                is_int,
                taken_true
            );
            const double score_to_subtract =
                static_cast<double>(g_instrumentation_static.depth_by_node[alternate_exit_id]) -
                branch_distance / (1.0 + branch_distance);
            g_GE_mark_state.record_marked_node(alternate_exit_id, score_to_subtract);
            break;
        }
        case sample_execution_mode::target_optimization: {
            if (g_target_sample_state.target_covered) {
                return;
            }
            const std::uint32_t alternate_exit_id = taken_true ? br_id + branch_count : br_id;
            const std::uint32_t required_exit_depth =
                g_instrumentation_static.ancestor_index_by_node_id_for_leaf_id[
                    g_target_sample_state.target_leaf_id
                ][alternate_exit_id];
            if (required_exit_depth == k_invalid_node_id) {
                return;
            }

            if (!g_target_sample_state.has_candidate_to_compute ||
                required_exit_depth > g_target_sample_state.max_satisfied_depth) {
                g_target_sample_state.has_candidate_to_compute = true;
                g_target_sample_state.max_satisfied_depth = required_exit_depth;
                g_target_sample_state.distance_computed = false;
                g_target_sample_state.cached_distance_compute_state =
                    state_for_distance_compute {lhs, rhs, cmp_id, is_int, taken_true};
                return;
            }

            if (required_exit_depth < g_target_sample_state.max_satisfied_depth) {
                return;
            }

            if (!g_target_sample_state.distance_computed) {
                const state_for_distance_compute& distance_compute_input =
                    g_target_sample_state.cached_distance_compute_state;
                g_target_sample_state.computed_distance = compute_distance(
                    distance_compute_input.lhs,
                    distance_compute_input.rhs,
                    distance_compute_input.cmp_id,
                    distance_compute_input.is_int,
                    distance_compute_input.taken_true
                );
                g_target_sample_state.distance_computed = true;
            }

            const double candidate_distance = compute_distance(
                lhs,
                rhs,
                cmp_id,
                is_int,
                taken_true
            );
            if (candidate_distance < g_target_sample_state.computed_distance) {
                g_target_sample_state.cached_distance_compute_state =
                    state_for_distance_compute {lhs, rhs, cmp_id, is_int, taken_true};
                g_target_sample_state.computed_distance = candidate_distance;
                g_target_sample_state.distance_computed = true;
            }
            break;
        }
    }
}
