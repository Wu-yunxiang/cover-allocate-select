#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

namespace ulp {

inline std::uint64_t ordered_double_key(double value) {
    std::uint64_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    constexpr std::uint64_t sign_mask = std::uint64_t(1) << 63;
    if ((bits & sign_mask) == 0) {
        return bits | sign_mask;
    } else {
        return ~bits;
    }
}

inline double double_from_ordered_key(std::uint64_t key) {
    constexpr std::uint64_t sign_mask = std::uint64_t(1) << 63;
    std::uint64_t bits = 0;
    if (key & sign_mask) {
        bits = key & ~sign_mask;
    } else {
        bits = ~key;
    }
    double value = 0.0;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

inline bool is_ordered_key_finite(std::uint64_t key) {
    constexpr std::uint64_t sign_mask = std::uint64_t(1) << 63;
    constexpr std::uint64_t exponent_mask = std::uint64_t(0x7FF) << 52;
    std::uint64_t bits = 0;
    if (key & sign_mask) {
        bits = key & ~sign_mask;
    } else {
        bits = ~key;
    }
    return ((bits & exponent_mask) >> 52) != 0x7FF;
}

inline double next_up(double value) {
    if (std::isnan(value) || value == std::numeric_limits<double>::infinity()) {
        return value;
    }
    if (value == 0.0 && std::signbit(value)) {
        return 5e-324;
    }
    std::uint64_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    if (value >= 0.0) {
        bits += 1;
    } else {
        bits -= 1;
    }
    double result = 0.0;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

inline double next_down(double value) {
    if (std::isnan(value) || value == -std::numeric_limits<double>::infinity()) {
        return value;
    }
    if (value == 0.0 && !std::signbit(value)) {
        return -5e-324;
    }
    std::uint64_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    if (value > 0.0) {
        bits -= 1;
    } else {
        bits += 1;
    }
    double result = 0.0;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

}  // namespace ulp