#pragma once

#include "process/components/optimizer/kernel/options.h"
#include "process/components/optimizer/kernel/powell.h"

#include <random>
#include <string>
#include <vector>

namespace optimizer_kernel {

struct basinhopping_result {
    std::vector<double> point;
    double value = 0.0;
    bool success = true;
    std::size_t iterations = 0;
    std::size_t function_evaluations = 0;
    std::size_t minimization_failures = 0;
    std::string message;
    powell_result lowest_optimization_result;
};

basinhopping_result minimize_with_basinhopping(
    const objective_function& objective,
    const std::vector<double>& start_point,
    std::mt19937_64& engine,
    const optimizer_options& options
);

}  // namespace optimizer_kernel
