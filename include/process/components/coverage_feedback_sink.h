#pragma once

#include <cstdint>
#include <vector>

class coverage_feedback_sink {
public:
    virtual ~coverage_feedback_sink() = default;

    virtual void record_new_coverage(
        const std::vector<std::uint32_t>& newly_covered_all_ids,
        const std::vector<std::uint32_t>& newly_covered_leaf_ids,
        std::uint64_t now_ns
    ) = 0;
};
