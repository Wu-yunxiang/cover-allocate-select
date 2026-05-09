#pragma once

#include <cstddef>
#include <cstdint>

namespace optimizer_kernel {

struct optimizer_options {
    std::uint32_t basinhopping_niter = 2;
    double basinhopping_stepsize = 300.0;
    double powell_xtol = 1e-12;
    double powell_ftol = 1e-12;
    std::size_t powell_maxiter = 0;
};

inline optimizer_options make_default_optimizer_options(std::size_t parameter_count) {
    optimizer_options options {};
    options.powell_maxiter = parameter_count * 1000;
    return options;
}

inline optimizer_options* g_optimizer_options = nullptr;

}  // namespace optimizer_kernel
