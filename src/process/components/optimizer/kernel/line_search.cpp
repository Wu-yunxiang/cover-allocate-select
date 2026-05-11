#include "process/components/optimizer/kernel/line_search.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace optimizer_kernel {
namespace {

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

struct bracket_data {
    double xa = 0.0;
    double xb = 0.0;
    double xc = 0.0;
    double fa = 0.0;
    double fb = 0.0;
    double fc = 0.0;
    std::size_t function_evaluations = 0;
};

class bracket_error : public std::runtime_error {
public:
    bracket_error(
        const std::string& message_in,
        bracket_data data_in
    )
        : std::runtime_error(message_in),
          data(std::move(data_in)) {}

    bracket_data data;
};

struct scalar_minimize_result {
    double x = 0.0;
    double fun = 0.0;
    std::size_t iterations = 0;
    std::size_t function_evaluations = 0;
    bool success = true;
    std::string message;
};

bracket_data bracket_minimum(
    const std::function<double(double)>& function,
    double xa = 0.0,
    double xb = 1.0,
    double grow_limit = 110.0,
    std::size_t max_iterations = 1000
) {
    constexpr double k_gold = 1.618034;
    constexpr double k_very_small_num = 1e-21;

    bracket_data data {};
    data.xa = xa;
    data.xb = xb;
    data.fa = function(data.xa);
    data.fb = function(data.xb);
    data.function_evaluations = 2;

    if (data.fa < data.fb) {
        std::swap(data.xa, data.xb);
        std::swap(data.fa, data.fb);
    }

    data.xc = data.xb + k_gold * (data.xb - data.xa);
    data.fc = function(data.xc);
    ++data.function_evaluations;

    std::size_t iteration = 0;
    while (data.fc < data.fb) {
        const double tmp1 = (data.xb - data.xa) * (data.fb - data.fc);
        const double tmp2 = (data.xb - data.xc) * (data.fb - data.fa);
        const double val = tmp2 - tmp1;
        const double denom = std::abs(val) < k_very_small_num
                                 ? 2.0 * k_very_small_num
                                 : 2.0 * val;
        double w = data.xb -
            ((data.xb - data.xc) * tmp2 - (data.xb - data.xa) * tmp1) / denom;
        const double wlim = data.xb + grow_limit * (data.xc - data.xb);
        const std::string message =
            "No valid bracket was found before the iteration limit was reached. "
            "Consider trying different initial points or increasing `maxiter`.";
        if (iteration > max_iterations) {
            throw std::runtime_error(message);
        }
        ++iteration;

        double fw = 0.0;
        if ((w - data.xc) * (data.xb - w) > 0.0) {
            fw = function(w);
            ++data.function_evaluations;
            if (fw < data.fc) {
                data.xa = data.xb;
                data.xb = w;
                data.fa = data.fb;
                data.fb = fw;
                break;
            }
            if (fw > data.fb) {
                data.xc = w;
                data.fc = fw;
                break;
            }
            w = data.xc + k_gold * (data.xc - data.xb);
            fw = function(w);
            ++data.function_evaluations;
        } else if ((w - wlim) * (wlim - data.xc) >= 0.0) {
            w = wlim;
            fw = function(w);
            ++data.function_evaluations;
        } else if ((w - wlim) * (data.xc - w) > 0.0) {
            fw = function(w);
            ++data.function_evaluations;
            if (fw < data.fc) {
                data.xb = data.xc;
                data.xc = w;
                w = data.xc + k_gold * (data.xc - data.xb);
                data.fb = data.fc;
                data.fc = fw;
                fw = function(w);
                ++data.function_evaluations;
            }
        } else {
            w = data.xc + k_gold * (data.xc - data.xb);
            fw = function(w);
            ++data.function_evaluations;
        }

        data.xa = data.xb;
        data.xb = data.xc;
        data.xc = w;
        data.fa = data.fb;
        data.fb = data.fc;
        data.fc = fw;
    }

    const bool cond1 =
        ((data.fb < data.fc) && (data.fb <= data.fa)) ||
        ((data.fb < data.fa) && (data.fb <= data.fc));
    const bool cond2 =
        (data.xa < data.xb && data.xb < data.xc) ||
        (data.xc < data.xb && data.xb < data.xa);
    const bool cond3 =
        std::isfinite(data.xa) && std::isfinite(data.xb) && std::isfinite(data.xc);
    if (!(cond1 && cond2 && cond3)) {
        throw bracket_error(
            "The algorithm terminated without finding a valid bracket. Consider trying different initial points.",
            data
        );
    }

    return data;
}

class brent_minimizer {
public:
    brent_minimizer(
        std::function<double(double)> function_in,
        double tolerance_in = 1.48e-8,
        std::size_t max_iterations_in = 500
    )
        : function(std::move(function_in)),
          tolerance(tolerance_in),
          max_iterations(max_iterations_in) {}

    void optimize() {
        bracket_data bracket = bracket_minimum(function);

        double x = bracket.xb;
        double w = bracket.xb;
        double v = bracket.xb;
        double fx = bracket.fb;
        double fw = bracket.fb;
        double fv = bracket.fb;
        double a = std::min(bracket.xa, bracket.xc);
        double b = std::max(bracket.xa, bracket.xc);
        double deltax = 0.0;
        double rat = 0.0;
        std::size_t iteration = 0;
        std::size_t function_evaluations = bracket.function_evaluations;

        while (iteration < max_iterations) {
            const double tol1 = tolerance * std::abs(x) + minimum_tolerance;
            const double tol2 = 2.0 * tol1;
            const double midpoint = 0.5 * (a + b);
            if (std::abs(x - midpoint) < (tol2 - 0.5 * (b - a))) {
                break;
            }

            if (std::abs(deltax) <= tol1) {
                deltax = (x >= midpoint) ? (a - x) : (b - x);
                rat = golden_constant * deltax;
            } else {
                const double tmp1 = (x - w) * (fx - fv);
                double tmp2 = (x - v) * (fx - fw);
                double p = (x - v) * tmp2 - (x - w) * tmp1;
                tmp2 = 2.0 * (tmp2 - tmp1);
                if (tmp2 > 0.0) {
                    p = -p;
                }
                tmp2 = std::abs(tmp2);
                const double dx_temp = deltax;
                deltax = rat;
                if ((p > tmp2 * (a - x)) &&
                    (p < tmp2 * (b - x)) &&
                    (std::abs(p) < std::abs(0.5 * tmp2 * dx_temp))) {
                    rat = p / tmp2;
                    const double u = x + rat;
                    if (((u - a) < tol2) || ((b - u) < tol2)) {
                        rat = midpoint - x >= 0.0 ? tol1 : -tol1;
                    }
                } else {
                    deltax = (x >= midpoint) ? (a - x) : (b - x);
                    rat = golden_constant * deltax;
                }
            }

            double u = 0.0;
            if (std::abs(rat) < tol1) {
                u = rat >= 0.0 ? x + tol1 : x - tol1;
            } else {
                u = x + rat;
            }
            const double fu = function(u);
            ++function_evaluations;

            if (fu > fx) {
                if (u < x) {
                    a = u;
                } else {
                    b = u;
                }
                if ((fu <= fw) || (w == x)) {
                    v = w;
                    w = u;
                    fv = fw;
                    fw = fu;
                } else if ((fu <= fv) || (v == x) || (v == w)) {
                    v = u;
                    fv = fu;
                }
            } else {
                if (u >= x) {
                    a = x;
                } else {
                    b = x;
                }
                v = w;
                w = x;
                x = u;
                fv = fw;
                fw = fx;
                fx = fu;
            }

            ++iteration;
        }

        minimum_x = x;
        minimum_value = fx;
        iterations = iteration;
        this->function_evaluations = function_evaluations;
    }

    scalar_minimize_result result() const {
        scalar_minimize_result result {};
        result.x = minimum_x;
        result.fun = minimum_value;
        result.iterations = iterations;
        result.function_evaluations = function_evaluations;
        result.success =
            iterations < max_iterations &&
            !(std::isnan(result.x) || std::isnan(result.fun));
        if (result.success) {
            result.message =
                "\nOptimization terminated successfully;\n"
                "The returned value satisfies the termination criteria\n"
                "(using xtol = " + std::to_string(tolerance) + " )";
        } else if (iterations >= max_iterations) {
            result.message = "\nMaximum number of iterations exceeded";
        } else {
            result.message = "NaN result encountered.";
        }
        return result;
    }

private:
    static constexpr double minimum_tolerance = 1.0e-11;
    static constexpr double golden_constant = 0.3819660;

    std::function<double(double)> function;
    double tolerance = 1.48e-8;
    std::size_t max_iterations = 500;
    double minimum_x = 0.0;
    double minimum_value = 0.0;
    std::size_t iterations = 0;
    std::size_t function_evaluations = 0;
};

scalar_minimize_result minimize_scalar_brent(
    const std::function<double(double)>& function,
    double xtol = 1.48e-8,
    std::size_t max_iterations = 500
) {
    if (xtol < 0.0) {
        throw std::invalid_argument("tolerance should be >= 0");
    }

    brent_minimizer minimizer(function, xtol, max_iterations);
    minimizer.optimize();
    return minimizer.result();
}

scalar_minimize_result recover_from_bracket_error(
    const std::function<double(double)>& function,
    double xtol
) {
    try {
        return minimize_scalar_brent(function, xtol);
    } catch (const bracket_error& error) {
        scalar_minimize_result result {};
        const bracket_data& data = error.data;
        const bool has_nan =
            std::isnan(data.xa) || std::isnan(data.xb) || std::isnan(data.xc) ||
            std::isnan(data.fa) || std::isnan(data.fb) || std::isnan(data.fc);
        if (has_nan) {
            result.x = std::numeric_limits<double>::quiet_NaN();
            result.fun = std::numeric_limits<double>::quiet_NaN();
        } else if (data.fa <= data.fb && data.fa <= data.fc) {
            result.x = data.xa;
            result.fun = data.fa;
        } else if (data.fb <= data.fa && data.fb <= data.fc) {
            result.x = data.xb;
            result.fun = data.fb;
        } else {
            result.x = data.xc;
            result.fun = data.fc;
        }
        result.iterations = 0;
        result.function_evaluations = data.function_evaluations;
        result.success = false;
        result.message = error.what();
        return result;
    }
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
        return line_search_result {
            current_value,
            point,
            std::vector<double>(direction.size(), 0.0)
        };
    }

    const std::function<double(double)> line_function =
        [&](double alpha) {
            return objective(add_scaled_direction(point, direction, alpha));
        };

    const scalar_minimize_result scalar_result =
        recover_from_bracket_error(line_function, tolerance);
    std::vector<double> direction_step(direction.size(), 0.0);
    for (std::size_t index = 0; index < direction.size(); ++index) {
        direction_step[index] = scalar_result.x * direction[index];
    }

    return line_search_result {
        scalar_result.fun,
        add_scaled_direction(point, direction, scalar_result.x),
        std::move(direction_step)
    };
}

}  // namespace optimizer_kernel
