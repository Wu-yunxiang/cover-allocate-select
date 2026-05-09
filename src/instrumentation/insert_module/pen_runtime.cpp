#include "instrumentation/insert_module/pen_runtime.h"

#include "instrumentation/function_execution_state.h"
#include "instrumentation/instrumentation_state.h"
#include "instrumentation/insert_module/cmp_encoding.h"
#include "task/generate_evaluate/GE_mark_state.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {

constexpr double k_branch_distance_epsilon = 1e-10;
constexpr double k_cannot_cmp_penalty = 1e6;

double clamp_non_negative(double value) {
    return value < 0.0 ? 0.0 : value;
}

double distance_to_alternate_exit(
    double lhs,
    double rhs,
    std::uint32_t cmp_id,
    bool is_int,
    bool taken_true
) {
    const bool target_true = !taken_true;
    const bool has_nan = std::isnan(lhs) || std::isnan(rhs);
    const bool has_inf = std::isinf(lhs) || std::isinf(rhs);
    if (!is_int && (has_nan || has_inf) &&
        cmp_id != cmp_encoding::kFcmpOrd &&
        cmp_id != cmp_encoding::kFcmpUno) {
        return k_cannot_cmp_penalty;
    }

    switch (cmp_id) {
    case cmp_encoding::kFcmpFalse:
        return target_true ? k_cannot_cmp_penalty : 0.0;
    case cmp_encoding::kFcmpTrue:
        return target_true ? 0.0 : k_cannot_cmp_penalty;

    case cmp_encoding::kIcmpEq:
    case cmp_encoding::kFcmpOeq:
    case cmp_encoding::kFcmpUeq:
        return target_true ? std::abs(lhs - rhs) : k_branch_distance_epsilon;

    case cmp_encoding::kIcmpNe:
    case cmp_encoding::kFcmpOne:
    case cmp_encoding::kFcmpUne:
        return target_true ? k_branch_distance_epsilon : std::abs(lhs - rhs);

    case cmp_encoding::kIcmpSgt:
    case cmp_encoding::kIcmpUgt:
    case cmp_encoding::kFcmpOgt:
    case cmp_encoding::kFcmpUgt:
        return target_true
                   ? clamp_non_negative(rhs - lhs + k_branch_distance_epsilon)
                   : clamp_non_negative(lhs - rhs);

    case cmp_encoding::kIcmpSge:
    case cmp_encoding::kIcmpUge:
    case cmp_encoding::kFcmpOge:
    case cmp_encoding::kFcmpUge:
        return target_true
                   ? clamp_non_negative(rhs - lhs)
                   : clamp_non_negative(lhs - rhs + k_branch_distance_epsilon);

    case cmp_encoding::kIcmpSlt:
    case cmp_encoding::kIcmpUlt:
    case cmp_encoding::kFcmpOlt:
    case cmp_encoding::kFcmpUlt:
        return target_true
                   ? clamp_non_negative(lhs - rhs + k_branch_distance_epsilon)
                   : clamp_non_negative(rhs - lhs);

    case cmp_encoding::kIcmpSle:
    case cmp_encoding::kIcmpUle:
    case cmp_encoding::kFcmpOle:
    case cmp_encoding::kFcmpUle:
        return target_true
                   ? clamp_non_negative(lhs - rhs)
                   : clamp_non_negative(rhs - lhs + k_branch_distance_epsilon);

    case cmp_encoding::kFcmpOrd:
    case cmp_encoding::kFcmpUno:
        return k_cannot_cmp_penalty;

    default:
        return k_cannot_cmp_penalty;
    }
}

}  // namespace

sample_execution_mode g_sample_execution_mode =
    sample_execution_mode::generate_scoring;

extern "C" void __pen(
    double lhs,
    double rhs,
    std::uint32_t br_id,
    std::uint32_t cmp_id,
    bool is_int,
    bool taken_true
) {
    const std::uint32_t branch_count =
        static_cast<std::uint32_t>(g_instrumentation_static.node_count / 2);
    const std::uint32_t taken_exit_id = taken_true ? br_id : br_id + branch_count;
    const std::uint32_t alternate_exit_id = taken_true ? br_id + branch_count : br_id;

    g_function_execution_state.record_newly_covered_node(taken_exit_id);
    if (g_instrumentation_static.is_leaf_node[taken_exit_id]) {
        g_function_execution_state.record_newly_covered_leaf(taken_exit_id);
    }

    const double branch_distance = distance_to_alternate_exit(
        lhs,
        rhs,
        cmp_id,
        is_int,
        taken_true
    );
    const double score_to_subtract =
        static_cast<double>(g_instrumentation_static.depth_by_node[alternate_exit_id]) -
        branch_distance / (1.0 + branch_distance);
    switch (g_sample_execution_mode) {
    case sample_execution_mode::generate_scoring:
    case sample_execution_mode::target_optimization:
        g_GE_mark_state.record_marked_node(alternate_exit_id, score_to_subtract);
        break;
    }
}
