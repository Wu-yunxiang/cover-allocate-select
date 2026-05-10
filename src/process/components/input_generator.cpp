#include "process/components/input_generator.h"

#include <algorithm>
#include <cstring>

namespace {

constexpr std::size_t k_pool_size = 4096;

constexpr double k_zero_threshold = 0.0434;
constexpr double k_tiny_subnormal_threshold = 0.0555;
constexpr double k_regular_subnormal_threshold = 0.0992;
constexpr double k_infinity_threshold = 0.1282;
constexpr double k_nan_threshold = 0.1694;

constexpr double k_full_range_threshold = 0.30;
constexpr double k_near_zero_threshold = 0.55;
constexpr double k_medium_bias_threshold = 0.80;

constexpr double k_zero_tail_threshold = 0.20;
constexpr double k_all_ones_tail_threshold = 0.35;
constexpr double k_low_bit_tail_threshold = 0.50;
constexpr double k_sparse_tail_threshold = 0.70;

constexpr double k_nan_low_only_threshold = 0.34;
constexpr double k_nan_high_only_threshold = 0.67;

constexpr std::uint64_t k_inf_exp_bits = std::uint64_t(0x7ff) << 52;
constexpr std::uint64_t k_all_ones_52 = (std::uint64_t(1) << 52) - 1;
constexpr std::uint64_t k_low_32_limit = std::uint64_t(1) << 32;
constexpr std::uint64_t k_high_20_limit = std::uint64_t(1) << 20;
constexpr std::uint64_t k_mantissa_limit = std::uint64_t(1) << 52;

}  // namespace

input_generator::input_generator(std::uint64_t seed, std::size_t parameter_count_in)
    : parameter_count(parameter_count_in),
      engine(seed) {}

void input_generator::next_input(double* input_buffer) {
    const std::size_t remaining_count = float_pool.size() - float_pool_index;
    if (remaining_count < parameter_count) {
        refill_pool();
    }

    std::copy_n(float_pool.data() + static_cast<std::ptrdiff_t>(float_pool_index), parameter_count, input_buffer);
    float_pool_index += parameter_count;
}

void input_generator::refill_pool() {
    const std::size_t refill_count = std::max(k_pool_size, parameter_count);
    float_pool.resize(refill_count);
    sample_float64_batch(float_pool.data(), refill_count);
    float_pool_index = 0;
}

void input_generator::sample_float64_batch(double* output_buffer, std::size_t size) {
    for (std::size_t index = 0; index < size; ++index) {
        output_buffer[index] = sample_float64_value();
    }
}

double input_generator::sample_float64_value() {
    const std::uint64_t sign_bit =
        std::uniform_int_distribution<std::uint64_t>(0, 1)(engine) << 63;
    const double random_class = unit_distribution(engine);

    if (random_class < k_zero_threshold) {
        return bits_to_double(sign_bit);
    }

    if (random_class < k_tiny_subnormal_threshold) {
        const std::uint64_t payload =
            std::uniform_int_distribution<std::uint64_t>(1, k_low_32_limit - 1)(engine);
        return bits_to_double(sign_bit | payload);
    }

    if (random_class < k_regular_subnormal_threshold) {
        const std::uint64_t payload =
            std::uniform_int_distribution<std::uint64_t>(k_low_32_limit, k_mantissa_limit - 1)(engine);
        return bits_to_double(sign_bit | payload);
    }

    if (random_class < k_infinity_threshold) {
        return bits_to_double(sign_bit | k_inf_exp_bits);
    }

    if (random_class < k_nan_threshold) {
        return bits_to_double(sign_bit | k_inf_exp_bits | sample_nan_payload());
    }

    const double mode = unit_distribution(engine);
    std::int64_t exponent = 0;
    if (mode < k_full_range_threshold) {
        exponent = std::uniform_int_distribution<std::int64_t>(-1022, 1023)(engine);
    } else if (mode < k_near_zero_threshold) {
        exponent = std::uniform_int_distribution<std::int64_t>(-20, 20)(engine);
    } else if (mode < k_medium_bias_threshold) {
        const std::int64_t magnitude = std::min<std::int64_t>(
            1022,
            static_cast<std::int64_t>(std::geometric_distribution<int>(0.025)(engine))
        );
        exponent = unit_distribution(engine) < 0.5 ? -magnitude : std::min<std::int64_t>(1023, magnitude);
    } else {
        const std::int64_t magnitude = 1023 - std::min<std::int64_t>(
            1023,
            static_cast<std::int64_t>(std::geometric_distribution<int>(0.02)(engine))
        );
        exponent = unit_distribution(engine) < 0.5 ? -magnitude : magnitude;
    }

    std::uint64_t mantissa = 0;
    const double mantissa_choice = unit_distribution(engine);
    if (mantissa_choice < k_zero_tail_threshold) {
        mantissa = 0;
    } else if (mantissa_choice < k_all_ones_tail_threshold) {
        mantissa = k_all_ones_52;
    } else if (mantissa_choice < k_low_bit_tail_threshold) {
        mantissa = 1;
    } else if (mantissa_choice < k_sparse_tail_threshold) {
        mantissa = sample_sparse_mantissa();
    } else {
        mantissa = std::uniform_int_distribution<std::uint64_t>(0, k_mantissa_limit - 1)(engine);
    }

    const std::uint64_t exponent_bits = static_cast<std::uint64_t>(exponent + 1023);
    return bits_to_double(sign_bit | (exponent_bits << 52) | mantissa);
}

std::uint64_t input_generator::sample_sparse_mantissa() {
    std::uint64_t mantissa = 0;
    const int bit_count = std::uniform_int_distribution<int>(1, 4)(engine);
    for (int bit_index = 0; bit_index < bit_count; ++bit_index) {
        const std::uint64_t position =
            std::uniform_int_distribution<std::uint64_t>(0, 51)(engine);
        mantissa |= std::uint64_t(1) << position;
    }
    return mantissa;
}

std::uint64_t input_generator::sample_nan_payload() {
    const double nan_mode = unit_distribution(engine);
    if (nan_mode < k_nan_low_only_threshold) {
        return std::uniform_int_distribution<std::uint64_t>(1, k_low_32_limit - 1)(engine);
    }

    if (nan_mode < k_nan_high_only_threshold) {
        const std::uint64_t high =
            std::uniform_int_distribution<std::uint64_t>(1, k_high_20_limit - 1)(engine);
        return high << 32;
    }

    return std::uniform_int_distribution<std::uint64_t>(1, k_mantissa_limit - 1)(engine);
}

double input_generator::bits_to_double(std::uint64_t bits) {
    double value = 0.0;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}
