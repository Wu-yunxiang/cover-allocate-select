#include "process/components/optimizer/ulp/ulp_refine.h"
#include "process/components/optimizer/ulp/ulp_bisection.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace ulp {

namespace {

constexpr std::uint64_t k_max_bracket_step = std::uint64_t(1) << 20;
constexpr int k_rounds = 3;

struct depth_progress_signal : std::exception {};

void process_dimension(
    std::vector<double>& point,
    std::size_t d,
    const ulp_evaluator& eval,
    std::uint32_t base_dg,
    double& best_raw
) {
    const std::uint64_t base_key = ordered_double_key(point[d]);
    if (!is_ordered_key_finite(base_key)) {
        return;
    }

    auto eval_point = [&](std::uint64_t key) -> ulp_eval_result {
        std::vector<double> pt = point;
        pt[d] = double_from_ordered_key(key);
        return eval(pt);
    };

    auto eval_offset = [&](std::uint64_t offset, int direction) -> double {
        std::uint64_t key =
            direction > 0 ? base_key + offset : base_key - offset;
        ulp_eval_result r = eval_point(key);
        if (r.depth_gap < base_dg) {
            point[d] = double_from_ordered_key(key);
            throw depth_progress_signal {};
        }
        if (r.depth_gap > base_dg) {
            return std::numeric_limits<double>::infinity();
        }
        return r.raw_distance;
    };

    // ── Step 1: platform-skip + find improving direction ──
    int dir = 0;
    std::uint64_t start_step = 0;
    double start_raw = 0.0;

    for (int sign = 1; sign >= -1; sign -= 2) {
        for (std::uint64_t step = 1; step <= k_max_bracket_step; step <<= 1) {
            std::uint64_t probe_key;
            if (sign > 0) {
                if (base_key > std::numeric_limits<std::uint64_t>::max() - step) break;
                probe_key = base_key + step;
            } else {
                if (base_key < step) break;
                probe_key = base_key - step;
            }
            if (!is_ordered_key_finite(probe_key)) break;

            ulp_eval_result sr = eval_point(probe_key);
            if (sr.depth_gap < base_dg) {
                point[d] = double_from_ordered_key(probe_key);
                throw depth_progress_signal {};
            }
            if (sr.depth_gap > base_dg) break;

            if (sr.raw_distance != best_raw) {
                if (sr.raw_distance < best_raw) {
                    dir = sign;
                    start_step = step;
                    start_raw = sr.raw_distance;
                }
                break;
            }
        }
        if (dir != 0) break;
    }

    if (dir == 0) return;

    // ── Step 2: bracket by doubling until first worsening ──
    std::uint64_t cur_step = start_step;
    double cur_raw = start_raw;
    bool bracket_found = false;
    std::uint64_t bad_step = 0;

    while (cur_step <= k_max_bracket_step / 2) {
        std::uint64_t next_step = cur_step * 2;
        std::uint64_t probe_key;
        if (dir > 0) {
            if (base_key > std::numeric_limits<std::uint64_t>::max() - next_step) break;
            probe_key = base_key + next_step;
        } else {
            if (base_key < next_step) break;
            probe_key = base_key - next_step;
        }
        if (!is_ordered_key_finite(probe_key)) break;

        ulp_eval_result sr = eval_point(probe_key);
        if (sr.depth_gap < base_dg) {
            point[d] = double_from_ordered_key(probe_key);
            throw depth_progress_signal {};
        }
        if (sr.depth_gap > base_dg) {
            bracket_found = true;
            bad_step = next_step;
            break;
        }
        if (sr.raw_distance > cur_raw) {
            bracket_found = true;
            bad_step = next_step;
            break;
        }

        cur_step = next_step;
        cur_raw = sr.raw_distance;
    }

    if (!bracket_found) {
        std::uint64_t final_key =
            dir > 0 ? base_key + cur_step : base_key - cur_step;
        point[d] = double_from_ordered_key(final_key);
        if (cur_raw < best_raw) best_raw = cur_raw;
        return;
    }

    // ── Step 3: cached-boundary binary search ──
    std::uint64_t L = 0;
    std::uint64_t R = bad_step;

    double fL = eval_offset(L, dir);
    double fR = eval_offset(R, dir);

    while (L < R) {
        std::uint64_t mid = L + (R - L) / 2;
        double fM  = eval_offset(mid, dir);
        double fM1 = eval_offset(mid + 1, dir);

        if (fM > fM1) {
            L = mid + 1;
            fL = fM1;
        } else if (fM < fM1) {
            R = mid;
            fR = fM;
        } else {
            if (fL > fM) {
                L = mid + 1;
                fL = fM1;
            } else if (fL < fM) {
                R = mid;
                fR = fM;
            } else if (fR > fM) {
                R = mid;
                fR = fM;
            } else if (fR < fM) {
                L = mid + 1;
                fL = fM1;
            } else {
                break;
            }
        }
    }

    std::uint64_t best_key = dir > 0 ? base_key + L : base_key - L;
    point[d] = double_from_ordered_key(best_key);
    if (fL < best_raw) best_raw = fL;
    return;
}

}  // namespace

ulp_refine_result ulp_refine(
    const ulp_evaluator& eval,
    const std::vector<double>& start_point
) {
    ulp_refine_result result;
    result.point = start_point;
    result.improved = false;
    const std::size_t dim = start_point.size();

    ulp_eval_result base = eval(result.point);
    const std::uint32_t baseline_dg = base.depth_gap;
    double best_raw = base.raw_distance;

    std::uint32_t remaining = k_rounds;
    while (remaining > 0) {
        const double round_start_raw = best_raw;

        try {
            for (std::size_t d = 0; d < dim; ++d) {
                process_dimension(result.point, d, eval,
                                  baseline_dg, best_raw);
            }
        } catch (const depth_progress_signal&) {
            result.improved = true;
            return result;
        }

        double improvement = round_start_raw - best_raw;
        if (improvement < round_start_raw /
                             static_cast<double>(remaining)) {
            break;
        }
        --remaining;
    }

    return result;
}

}  // namespace ulp