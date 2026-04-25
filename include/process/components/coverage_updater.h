#pragma once

#include "shared/shared_state.h"

#include <cstdint>
#include <vector>

class coverage_updater {
public:
    coverage_updater(
        shared_state& shared_ref,
        std::vector<std::uint32_t>& round_newly_covered_leaf_ids_ref
    );

    void update_new_coverage(std::uint64_t now_ns);

protected:
    shared_state& shared;
    std::vector<std::uint32_t>& round_newly_covered_leaf_ids;
};

inline coverage_updater* g_coverage_updater = nullptr;
