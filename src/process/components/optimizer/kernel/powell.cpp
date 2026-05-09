#include "process/components/optimizer/kernel/powell.h"

#include <cmath>
#include <limits>

namespace optimizer_kernel {
namespace {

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

bool all_zero(const std::vector<double>& values) {
    for (double value : values) {
        if (value != 0.0) {
            return false;
        }
    }
    return true;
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

}  // namespace

powell_result minimize_with_powell(
    const objective_function& objective,
    const std::vector<double>& start_point,
    const optimizer_options& options
) {
    powell_result result {};
    result.point = start_point;
    result.value = objective(result.point);

    if (start_point.empty()) {
        return result;
    }

    const std::size_t max_iterations =
        options.powell_maxiter == 0
            ? start_point.size() * 1000
            : options.powell_maxiter;
    std::vector<std::vector<double>> directions =
        make_identity_directions(start_point.size());

    for (std::size_t iteration = 0; iteration < max_iterations; ++iteration) {
        const std::vector<double> point_before_iteration = result.point;
        const double value_before_iteration = result.value;
        std::size_t biggest_drop_direction = 0;
        double biggest_drop = 0.0;

        for (std::size_t direction_index = 0; direction_index < directions.size(); ++direction_index) {
            const double value_before_direction = result.value;
            const line_search_result line_result = line_search_powell(
                objective,
                result.point,
                directions[direction_index],
                options.powell_xtol * 100.0,
                result.value
            );
            result.point = line_result.point;
            result.value = line_result.value;

            const double drop = value_before_direction - result.value;
            if (drop > biggest_drop) {
                biggest_drop = drop;
                biggest_drop_direction = direction_index;
            }
        }

        result.iterations = iteration + 1;
        const double bound =
            options.powell_ftol *
                (std::abs(value_before_iteration) + std::abs(result.value)) +
            1e-20;
        if (2.0 * (value_before_iteration - result.value) <= bound) {
            return result;
        }
        if (!std::isfinite(result.value)) {
            result.success = false;
            return result;
        }

        std::vector<double> extrapolated_direction = subtract_vectors(
            result.point,
            point_before_iteration
        );
        if (all_zero(extrapolated_direction)) {
            continue;
        }

        const std::vector<double> extrapolated_point = add_vectors(
            result.point,
            extrapolated_direction
        );
        const double extrapolated_value = objective(extrapolated_point);

        if (value_before_iteration > extrapolated_value) {
            double t = 2.0 *
                (value_before_iteration + extrapolated_value - 2.0 * result.value);
            double temp = value_before_iteration - result.value - biggest_drop;
            t *= temp * temp;
            temp = value_before_iteration - extrapolated_value;
            t -= biggest_drop * temp * temp;
            if (t < 0.0) {
                const line_search_result extra_line_result = line_search_powell(
                    objective,
                    result.point,
                    extrapolated_direction,
                    options.powell_xtol * 100.0,
                    result.value
                );
                if (!all_zero(extra_line_result.direction_step)) {
                    directions[biggest_drop_direction] = directions.back();
                    directions.back() = extra_line_result.direction_step;
                }
                result.point = extra_line_result.point;
                result.value = extra_line_result.value;
            }
        }
    }

    return result;
}

}  // namespace optimizer_kernel
