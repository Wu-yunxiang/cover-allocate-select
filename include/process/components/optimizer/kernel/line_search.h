#pragma once

#include <functional>
#include <vector>

namespace optimizer_kernel {

using objective_function = std::function<double(const std::vector<double>&)>;

struct line_search_result {
    double value = 0.0;
    std::vector<double> point;
    std::vector<double> direction_step;
};

line_search_result line_search_powell(
    const objective_function& objective,
    const std::vector<double>& point,
    const std::vector<double>& direction,
    double tolerance,
    double current_value
);

}  // namespace optimizer_kernel
