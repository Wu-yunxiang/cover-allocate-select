#pragma once

#include <cstdint>
#include <functional>
#include <vector>

namespace ulp {

struct ulp_eval_result {
    double raw_distance = 0.0;
    std::uint32_t depth_gap = 0;
};

using ulp_evaluator = std::function<ulp_eval_result(const std::vector<double>&)>;

struct ulp_refine_result {
    std::vector<double> point;
    bool improved = false;
};

ulp_refine_result ulp_refine(
    const ulp_evaluator& eval,
    const std::vector<double>& start_point
);

}  // namespace ulp