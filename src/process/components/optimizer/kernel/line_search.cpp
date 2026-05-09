#include "process/components/optimizer/kernel/line_search.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace optimizer_kernel {
namespace {

constexpr double k_golden_ratio = 0.6180339887498948482;
constexpr double k_initial_alpha = 1.0;
constexpr double k_expand_ratio = 2.0;
constexpr std::size_t k_max_expand_steps = 24;
constexpr std::size_t k_max_search_steps = 96;

std::vector<double> add_scaled_direction(
    const std::vector<double>& point,
    const std::vector<double>& direction,
    double alpha
) {
    std::vector<double> candidate = point;
    for (std::size_t index = 0; index < candidate.size(); ++index) {
        candidate[index] += alpha * direction[index];
    }
    return candidate;
}

bool direction_is_zero(const std::vector<double>& direction) {
    for (double value : direction) {
        if (value != 0.0) {
            return false;
        }
    }
    return true;
}

double evaluate_line(
    const objective_function& objective,
    const std::vector<double>& point,
    const std::vector<double>& direction,
    double alpha
) {
    return objective(add_scaled_direction(point, direction, alpha));
}

struct bracket_result {
    double left = 0.0;
    double right = 0.0;
};

bracket_result bracket_line_minimum(
    const objective_function& objective,
    const std::vector<double>& point,
    const std::vector<double>& direction,
    double current_value
) {
    double a = 0.0;
    double fa = current_value;

    double b = k_initial_alpha;
    double fb = evaluate_line(objective, point, direction, b);
    if (fb >= fa) {
        const double negative_alpha = -k_initial_alpha;
        const double negative_value = evaluate_line(
            objective,
            point,
            direction,
            negative_alpha
        );
        if (negative_value >= fa) {
            return {-k_initial_alpha, k_initial_alpha};
        }
        b = negative_alpha;
        fb = negative_value;
    }

    double c = b * k_expand_ratio;
    double fc = evaluate_line(objective, point, direction, c);
    std::size_t expand_step = 0;
    while (fc < fb && expand_step < k_max_expand_steps) {
        a = b;
        fa = fb;
        b = c;
        fb = fc;
        c = b * k_expand_ratio;
        fc = evaluate_line(objective, point, direction, c);
        ++expand_step;
    }

    return {std::min(a, c), std::max(a, c)};
}

}  // namespace

line_search_result line_search_powell(
    const objective_function& objective,
    const std::vector<double>& point,
    const std::vector<double>& direction,
    double tolerance,
    double current_value
) {
    if (direction_is_zero(direction)) {
        return line_search_result {current_value, point, std::vector<double>(direction.size(), 0.0)};
    }

    const bracket_result bracket = bracket_line_minimum(
        objective,
        point,
        direction,
        current_value
    );
    double left = bracket.left;
    double right = bracket.right;

    double x1 = right - k_golden_ratio * (right - left);
    double x2 = left + k_golden_ratio * (right - left);
    double f1 = evaluate_line(objective, point, direction, x1);
    double f2 = evaluate_line(objective, point, direction, x2);

    for (std::size_t step = 0; step < k_max_search_steps; ++step) {
        if (std::abs(right - left) <= tolerance * (std::abs(x1) + std::abs(x2) + 1.0)) {
            break;
        }

        if (f1 <= f2) {
            right = x2;
            x2 = x1;
            f2 = f1;
            x1 = right - k_golden_ratio * (right - left);
            f1 = evaluate_line(objective, point, direction, x1);
        } else {
            left = x1;
            x1 = x2;
            f1 = f2;
            x2 = left + k_golden_ratio * (right - left);
            f2 = evaluate_line(objective, point, direction, x2);
        }
    }

    const double alpha = (f1 <= f2) ? x1 : x2;
    const double value = (f1 <= f2) ? f1 : f2;
    std::vector<double> direction_step(direction.size(), 0.0);
    for (std::size_t index = 0; index < direction.size(); ++index) {
        direction_step[index] = alpha * direction[index];
    }

    return line_search_result {
        value,
        add_scaled_direction(point, direction, alpha),
        std::move(direction_step)
    };
}

}  // namespace optimizer_kernel
