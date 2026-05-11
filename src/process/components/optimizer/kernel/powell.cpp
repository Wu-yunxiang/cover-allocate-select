#include "process/components/optimizer/kernel/powell.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace optimizer_kernel {
namespace {

class max_function_call_error : public std::runtime_error {
public:
    max_function_call_error()
        : std::runtime_error("Too many function calls") {}
};

std::vector<std::vector<double>> make_identity_directions(std::size_t dimension) {
    std::vector<std::vector<double>> directions(
        dimension,
        std::vector<double>(dimension, 0.0)
    );
    for (std::size_t index = 0; index < dimension; ++index) {
        directions[index][index] = 1.0;
    }
    return directions;
}

bool any_non_zero(const std::vector<double>& values) {
    for (double value : values) {
        if (value != 0.0) {
            return true;
        }
    }
    return false;
}

std::vector<double> subtract_vectors(
    const std::vector<double>& lhs,
    const std::vector<double>& rhs
) {
    std::vector<double> result(lhs.size(), 0.0);
    for (std::size_t index = 0; index < lhs.size(); ++index) {
        result[index] = lhs[index] - rhs[index];
    }
    return result;
}

std::vector<double> add_vectors(
    const std::vector<double>& lhs,
    const std::vector<double>& rhs
) {
    std::vector<double> result(lhs.size(), 0.0);
    for (std::size_t index = 0; index < lhs.size(); ++index) {
        result[index] = lhs[index] + rhs[index];
    }
    return result;
}

constexpr const char* k_success_message = "Optimization terminated successfully.";
constexpr const char* k_maxfev_message =
    "Maximum number of function evaluations has been exceeded.";
constexpr const char* k_maxiter_message =
    "Maximum number of iterations has been exceeded.";
constexpr const char* k_nan_message = "NaN result encountered.";

}  // namespace

powell_result minimize_with_powell(
    const objective_function& objective,
    const std::vector<double>& start_point,
    const optimizer_options& options
) {
    powell_result result {};
    std::vector<double> x = start_point;
    const std::size_t dimension = x.size();

    std::size_t max_iterations = 0;
    std::size_t max_function_evaluations = 0;
    if (options.powell_maxiter == 0) {
        max_iterations = dimension * 1000;
        max_function_evaluations = dimension * 1000;
    } else {
        max_iterations = options.powell_maxiter;
        max_function_evaluations = std::numeric_limits<std::size_t>::max();
    }

    std::size_t function_calls = 0;
    const objective_function wrapped_objective =
        [&](const std::vector<double>& candidate) {
            if (function_calls >= max_function_evaluations) {
                throw max_function_call_error {};
            }
            ++function_calls;
            return objective(candidate);
        };

    std::vector<std::vector<double>> directions =
        make_identity_directions(dimension);
    double function_value = wrapped_objective(x);
    std::vector<double> x_before_iteration = x;
    std::size_t iteration = 0;

    while (true) {
        try {
            const double function_value_before_iteration = function_value;
            std::size_t biggest_drop_direction = 0;
            double biggest_drop = 0.0;

            for (std::size_t direction_index = 0; direction_index < dimension; ++direction_index) {
                const double value_before_direction = function_value;
                line_search_result line_result = line_search_powell(
                    wrapped_objective,
                    x,
                    directions[direction_index],
                    options.powell_xtol * 100.0,
                    function_value
                );
                function_value = line_result.value;
                x = std::move(line_result.point);
                if ((value_before_direction - function_value) > biggest_drop) {
                    biggest_drop = value_before_direction - function_value;
                    biggest_drop_direction = direction_index;
                }
            }

            ++iteration;
            const double bound =
                options.powell_ftol *
                    (std::abs(function_value_before_iteration) + std::abs(function_value)) +
                1e-20;
            if (2.0 * (function_value_before_iteration - function_value) <= bound) {
                break;
            }
            if (function_calls >= max_function_evaluations) {
                break;
            }
            if (iteration >= max_iterations) {
                break;
            }
            if (std::isnan(function_value_before_iteration) && std::isnan(function_value)) {
                break;
            }

            std::vector<double> extrapolated_direction =
                subtract_vectors(x, x_before_iteration);
            x_before_iteration = x;
            std::vector<double> extrapolated_point =
                add_vectors(x, extrapolated_direction);
            const double extrapolated_value = wrapped_objective(extrapolated_point);

            if (function_value_before_iteration > extrapolated_value) {
                double t = 2.0 *
                    (function_value_before_iteration + extrapolated_value -
                     2.0 * function_value);
                double temp = function_value_before_iteration -
                    function_value - biggest_drop;
                t *= temp * temp;
                temp = function_value_before_iteration - extrapolated_value;
                t -= biggest_drop * temp * temp;
                if (t < 0.0) {
                    line_search_result extra_line_result = line_search_powell(
                        wrapped_objective,
                        x,
                        extrapolated_direction,
                        options.powell_xtol * 100.0,
                        function_value
                    );
                    function_value = extra_line_result.value;
                    x = std::move(extra_line_result.point);
                    if (any_non_zero(extra_line_result.direction_step)) {
                        directions[biggest_drop_direction] = directions.back();
                        directions.back() = std::move(extra_line_result.direction_step);
                    }
                }
            }
        } catch (const max_function_call_error&) {
            break;
        }
    }

    int status = 0;
    const char* message = k_success_message;
    if (function_calls >= max_function_evaluations) {
        status = 1;
        message = k_maxfev_message;
    } else if (iteration >= max_iterations) {
        status = 2;
        message = k_maxiter_message;
    } else if (std::isnan(function_value)) {
        status = 3;
        message = k_nan_message;
    } else {
        for (double value : x) {
            if (std::isnan(value)) {
                status = 3;
                message = k_nan_message;
                break;
            }
        }
    }

    result.point = std::move(x);
    result.value = function_value;
    result.success = (status == 0);
    result.iterations = iteration;
    result.function_evaluations = function_calls;
    result.status = status;
    result.message = message;
    result.directions = std::move(directions);
    return result;
}

}  // namespace optimizer_kernel
