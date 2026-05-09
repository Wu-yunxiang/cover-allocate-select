#include "process/components/optimizer/kernel/basinhopping.h"

#include <cmath>
#include <random>

namespace optimizer_kernel {
namespace {

constexpr double k_metropolis_temperature = 1.0;

bool metropolis_accept(
    double new_value,
    double old_value,
    std::mt19937_64& engine
) {
    if (new_value <= old_value) {
        return true;
    }

    const double exponent = -(new_value - old_value) / k_metropolis_temperature;
    const double acceptance_probability = std::exp(std::min(0.0, exponent));
    std::uniform_real_distribution<double> distribution(0.0, 1.0);
    return acceptance_probability >= distribution(engine);
}

std::vector<double> make_displaced_point(
    const std::vector<double>& point,
    double stepsize,
    std::mt19937_64& engine
) {
    std::vector<double> displaced = point;
    std::uniform_real_distribution<double> distribution(-stepsize, stepsize);
    for (double& value : displaced) {
        value += distribution(engine);
    }
    return displaced;
}

}  // namespace

basinhopping_result minimize_with_basinhopping(
    const objective_function& objective,
    const std::vector<double>& start_point,
    std::mt19937_64& engine,
    const optimizer_options& options
) {
    const powell_result initial_local_minimum = minimize_with_powell(
        objective,
        start_point,
        options
    );

    powell_result current_local_minimum = initial_local_minimum;
    powell_result best_local_minimum = initial_local_minimum;

    for (std::uint32_t iteration = 0; iteration < options.basinhopping_niter; ++iteration) {
        const std::vector<double> displaced_point = make_displaced_point(
            current_local_minimum.point,
            options.basinhopping_stepsize,
            engine
        );
        const powell_result candidate_local_minimum = minimize_with_powell(
            objective,
            displaced_point,
            options
        );

        if (candidate_local_minimum.value < best_local_minimum.value) {
            best_local_minimum = candidate_local_minimum;
        }
        if (metropolis_accept(
                candidate_local_minimum.value,
                current_local_minimum.value,
                engine
            )) {
            current_local_minimum = candidate_local_minimum;
        }
    }

    return basinhopping_result {
        best_local_minimum.point,
        best_local_minimum.value,
        best_local_minimum.success
    };
}

}  // namespace optimizer_kernel
