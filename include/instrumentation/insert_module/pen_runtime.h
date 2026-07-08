#pragma once

#include <cstdint>

enum class sample_execution_mode {
    generate_scoring,
    target_optimization,
};

extern sample_execution_mode g_sample_execution_mode;

struct state_for_distance_compute {
    double lhs = 0.0;
    double rhs = 0.0;
    std::uint32_t cmp_id = 0;
    bool is_int = false;
    bool taken_true = false;
};

struct target_sample_state {
    std::uint32_t target_leaf_id = 0;
    bool target_covered = false;
    bool has_candidate_to_compute = false;
    std::uint32_t max_satisfied_depth = 0;
    bool distance_computed = false;
    double computed_distance = 0.0;
    state_for_distance_compute cached_distance_compute_state {};
};

extern target_sample_state g_target_sample_state;

void initialize_target_sample_state(std::uint32_t target_leaf_id);
double compute_current_target_score(
    std::uint32_t& out_depth_gap,
    double& out_raw_distance
);

extern "C" void __pen(
    double lhs,
    double rhs,
    std::uint32_t br_id,
    std::uint32_t cmp_id,
    bool is_int,
    bool taken_true
);
