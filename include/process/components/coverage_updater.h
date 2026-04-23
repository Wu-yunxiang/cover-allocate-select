#pragma once

#include <cstdint>
#include <vector>

class coverage_updater {
public:
    virtual ~coverage_updater() = default;

    virtual void update_new_coverage(
        const std::vector<std::uint32_t>& newly_covered_all_ids,
        const std::vector<std::uint32_t>& newly_covered_leaf_ids
    ) = 0;
};
