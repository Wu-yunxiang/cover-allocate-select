#include "process/components/optimizer/kernel/basinhopping.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace optimizer_kernel {
namespace {

constexpr double k_metropolis_temperature = 1.0;
constexpr std::size_t k_stepsize_interval = 50;
constexpr double k_target_accept_rate = 0.5;
constexpr double k_stepwise_factor = 0.9;

class storage {
public:
    explicit storage(const powell_result& minimum_result) {
        add(minimum_result);
    }

    bool update(const powell_result& minimum_result) {
        if (minimum_result.success &&
            (minimum_result.value < minimum_result_.value || !minimum_result_.success)) {
            add(minimum_result);
            return true;
        }
        return false;
    }

    const powell_result& lowest() const {
        return minimum_result_;
    }

private:
    void add(const powell_result& minimum_result) {
        minimum_result_ = minimum_result;
    }

    powell_result minimum_result_ {};
};

class random_displacement {
public:
    random_displacement(
        double stepsize_in,
        std::mt19937_64& engine_in
    )
        : stepsize(stepsize_in),
          engine(engine_in) {}

    std::vector<double>& operator()(std::vector<double>& x) {
        std::uniform_real_distribution<double> distribution(-stepsize, stepsize);
        for (double& value : x) {
            value += distribution(engine);
        }
        return x;
    }

    double stepsize = 0.5;

private:
    std::mt19937_64& engine;
};

class adaptive_stepsize {
public:
    adaptive_stepsize(
        random_displacement& take_step_in,
        double accept_rate_in = k_target_accept_rate,
        std::size_t interval_in = k_stepsize_interval,
        double factor_in = k_stepwise_factor
    )
        : take_step_impl(take_step_in),
          target_accept_rate(accept_rate_in),
          interval(interval_in),
          factor(factor_in) {}

    std::vector<double>& operator()(std::vector<double>& x) {
        ++nstep;
        ++nstep_total;
        if (nstep % interval == 0) {
            adjust_step_size();
        }
        return take_step_impl(x);
    }

    void report(bool accept) {
        if (accept) {
            ++naccept;
        }
    }

private:
    void adjust_step_size() {
        const double accept_rate =
            nstep == 0 ? 0.0 : static_cast<double>(naccept) / static_cast<double>(nstep);
        if (accept_rate > target_accept_rate) {
            take_step_impl.stepsize /= factor;
        } else {
            take_step_impl.stepsize *= factor;
        }
    }

    random_displacement& take_step_impl;
    double target_accept_rate = k_target_accept_rate;
    std::size_t interval = k_stepsize_interval;
    double factor = k_stepwise_factor;
    std::size_t nstep = 0;
    std::size_t nstep_total = 0;
    std::size_t naccept = 0;
};

class metropolis {
public:
    metropolis(
        double temperature,
        std::mt19937_64& engine_in
    )
        : beta(temperature != 0.0
                   ? 1.0 / temperature
                   : std::numeric_limits<double>::infinity()),
          engine(engine_in) {}

    bool operator()(
        const powell_result& new_result,
        const powell_result& old_result
    ) {
        const double product = -(new_result.value - old_result.value) * beta;
        const double weight = std::exp(
            std::min(0.0, std::isnan(product) ? 0.0 : product)
        );
        std::uniform_real_distribution<double> distribution(0.0, 1.0);
        const double random_value = distribution(engine);
        return weight >= random_value &&
            (new_result.success || !old_result.success);
    }

private:
    double beta = 1.0;
    std::mt19937_64& engine;
};

class basinhopping_runner {
public:
    basinhopping_runner(
        const std::vector<double>& start_point,
        const objective_function& objective,
        adaptive_stepsize& step_taking_in,
        metropolis& accept_test_in,
        const optimizer_options& options_in
    )
        : x(start_point),
          step_taking(step_taking_in),
          accept_test(accept_test_in),
          options(options_in),
          objective(objective) {
        powell_result minimum_result = minimize_with_powell(objective, x, options);
        if (!minimum_result.success) {
            ++minimization_failures;
        }
        x = minimum_result.point;
        energy = minimum_result.value;
        incumbent_minimum = minimum_result;
        minimum_storage = storage(minimum_result);
        function_evaluations = minimum_result.function_evaluations;
    }

    bool one_cycle() {
        ++step_count;
        bool accept = false;
        powell_result minimum_result {};
        std::tie(accept, minimum_result) = monte_carlo_step();

        bool new_global_minimum = false;
        if (accept) {
            energy = minimum_result.value;
            x = minimum_result.point;
            incumbent_minimum = minimum_result;
            new_global_minimum = minimum_storage.update(minimum_result);
        }

        trial_point = minimum_result.point;
        trial_energy = minimum_result.value;
        accepted = accept;
        return new_global_minimum;
    }

    const powell_result& lowest_optimization_result() const {
        return minimum_storage.lowest();
    }

    std::size_t function_evaluations = 0;
    std::size_t minimization_failures = 0;
    std::size_t step_count = 0;
    std::vector<double> trial_point;
    double trial_energy = 0.0;
    bool accepted = false;

private:
    std::pair<bool, powell_result> monte_carlo_step() {
        std::vector<double> x_after_step = x;
        x_after_step = step_taking(x_after_step);

        powell_result minimum_result =
            minimize_with_powell(objective, x_after_step, options);
        if (!minimum_result.success) {
            ++minimization_failures;
        }
        function_evaluations += minimum_result.function_evaluations;

        const bool accept = accept_test(minimum_result, incumbent_minimum);
        step_taking.report(accept);
        return {accept, std::move(minimum_result)};
    }

    std::vector<double> x;
    double energy = 0.0;
    adaptive_stepsize& step_taking;
    metropolis& accept_test;
    const optimizer_options& options;
    const objective_function& objective;
    powell_result incumbent_minimum {};
    storage minimum_storage = storage(powell_result {});
};

}  // namespace

basinhopping_result minimize_with_basinhopping(
    const objective_function& objective,
    const std::vector<double>& start_point,
    std::mt19937_64& engine,
    const optimizer_options& options
) {
    random_displacement displacement(options.basinhopping_stepsize, engine);
    adaptive_stepsize step_taking(
        displacement,
        k_target_accept_rate,
        k_stepsize_interval,
        k_stepwise_factor
    );
    metropolis accept_test(k_metropolis_temperature, engine);
    basinhopping_runner runner(
        start_point,
        objective,
        step_taking,
        accept_test,
        options
    );

    const std::size_t niter_success = options.basinhopping_niter + 2;
    std::size_t unchanged_global_minimum_count = 0;
    std::size_t last_iteration_index = 0;
    bool ran_iteration = false;
    std::string message =
        "requested number of basinhopping iterations completed successfully";
    for (std::size_t iteration = 0; iteration < options.basinhopping_niter; ++iteration) {
        ran_iteration = true;
        last_iteration_index = iteration;
        const bool new_global_minimum = runner.one_cycle();
        ++unchanged_global_minimum_count;
        if (new_global_minimum) {
            unchanged_global_minimum_count = 0;
        } else if (unchanged_global_minimum_count > niter_success) {
            message = "success condition satisfied";
            break;
        }
    }

    basinhopping_result result {};
    result.lowest_optimization_result = runner.lowest_optimization_result();
    result.point = result.lowest_optimization_result.point;
    result.value = result.lowest_optimization_result.value;
    result.message = message;
    result.iterations = ran_iteration ? (last_iteration_index + 1) : 1;
    result.function_evaluations = runner.function_evaluations;
    result.minimization_failures = runner.minimization_failures;
    result.success = result.lowest_optimization_result.success;
    return result;
}

}  // namespace optimizer_kernel
