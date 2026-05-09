#pragma once

#include <cstdint>

enum class sample_execution_mode {
    generate_scoring,
    target_optimization,
};

extern sample_execution_mode g_sample_execution_mode;

extern "C" void __pen(
    double lhs,
    double rhs,
    std::uint32_t br_id,
    std::uint32_t cmp_id,
    bool is_int,
    bool taken_true
);
