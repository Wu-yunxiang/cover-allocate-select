#pragma once

#include "shared/shared_state.h"

#include <cstdint>
#include <vector>

class generate_evaluate_task;

class coverage_updater {
public:
    coverage_updater(
        shared_state& shared_ref,
        std::vector<std::uint32_t>& round_newly_covered_leaf_ids_ref,
        generate_evaluate_task& generate_evaluate_task_ref
    );

    void update_new_coverage(
        const std::vector<std::uint32_t>& newly_covered_all_ids,
        const std::vector<std::uint32_t>& newly_covered_leaf_ids
    );

protected:
    shared_state& shared;
    std::vector<std::uint32_t>& round_newly_covered_leaf_ids;
    generate_evaluate_task& generate_evaluate_task_instance;
};

inline coverage_updater* g_coverage_updater = nullptr;
