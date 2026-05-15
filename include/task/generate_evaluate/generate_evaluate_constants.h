#pragma once

#include <cstdint>
#include <limits>

inline constexpr std::uint16_t k_generate_collection_limit = 1000;
inline constexpr std::uint32_t k_generate_capacity_limit_after_collection = 500;
inline constexpr std::uint64_t k_invalid_elapsed_ns = std::numeric_limits<std::uint64_t>::max();
inline constexpr double k_invalid_threshold = std::numeric_limits<double>::infinity();
inline constexpr double k_padding_score = 1024.0;
