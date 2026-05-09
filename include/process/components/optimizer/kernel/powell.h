#pragma once

#include "process/components/optimizer/kernel/line_search.h"
#include "process/components/optimizer/kernel/options.h"

#include <cstddef>
#include <vector>

namespace optimizer_kernel {

struct powell_result {
    std::vector<double> point;
    double value = 0.0;
    bool success = true;
    std::size_t iterations = 0;
};

powell_result minimize_with_powell(
    const objective_function& objective,
    const std::vector<double>& start_point,
    const optimizer_options& options
);

}  // namespace optimizer_kernel
