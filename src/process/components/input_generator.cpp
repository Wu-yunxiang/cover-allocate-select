#include "process/components/input_generator.h"

#include <algorithm>
#include <cstring>

namespace {

constexpr std::size_t k_pool_size = 4096;

constexpr std::uint64_t k_bucket_exp_min[12] = {
    0, 1, 969, 972, 1023, 1024, 1052, 1056, 1077, 1087, 1151, 2047
};
constexpr std::uint64_t k_bucket_exp_max[12] = {
    0, 968, 971, 1022, 1023, 1051, 1055, 1076, 1086, 1150, 2046, 2047
};
constexpr std::uint32_t k_sign_positive[12] = {
    50, 50, 50, 85, 85, 80, 75, 75, 15, 50, 50, 30
};
constexpr std::uint32_t k_bucket_dict_prob[12] = {
    30, 15, 25, 30, 35, 30, 45, 35, 40, 25, 40, 0
};
constexpr std::uint32_t k_theme_wheel_cdf[12] = {
    5, 10, 15, 30, 45, 60, 70, 78, 85, 90, 95, 100
};
constexpr std::uint32_t k_markov_value_cdf[12][12] = {
    {65, 72, 77, 81, 85, 88, 89, 90, 90, 91, 92, 100},
    { 6, 70, 78, 83, 87, 89, 90, 91, 91, 92, 93, 100},
    { 4, 10, 72, 80, 85, 88, 89, 90, 90, 91, 92, 100},
    { 3,  5, 10, 68, 80, 86, 88, 89, 90, 91, 92, 100},
    { 2,  4,  6, 12, 70, 84, 87, 89, 90, 91, 92, 100},
    { 2,  3,  4,  7, 12, 72, 84, 87, 89, 90, 92, 100},
    { 2,  2,  3,  4,  6, 12, 75, 86, 89, 90, 92, 100},
    { 2,  2,  2,  3,  4,  7, 14, 75, 87, 90, 92, 100},
    { 2,  2,  2,  2,  4,  6,  8, 15, 78, 89, 92, 100},
    { 2,  2,  2,  2,  3,  5,  6,  8, 15, 78, 91, 100},
    { 2,  3,  3,  3,  4,  5,  6,  7,  9, 16, 82, 100},
    { 5,  6,  7,  8, 10, 12, 13, 14, 15, 17, 22, 100}
};

constexpr std::uint64_t k_inf_bits = std::uint64_t(0x7FF) << 52;
constexpr std::uint64_t k_nan_bits = 0x7FF8000000000000ULL;
constexpr std::uint64_t k_mantissa_mask = (std::uint64_t(1) << 52) - 1;
constexpr std::uint64_t k_sign_mask = std::uint64_t(1) << 63;

const double k_dict_data[] = {
    0.0, 5e-324,
    1.401298464324817e-45, 1.175494351e-38, 2.2250738585072014e-308,
    2.2204460492503131e-16,
    4.440892098500626e-16, 0.3333333333333333, 0.5, 0.9999999999999999,
    1.0, 1.25, 1.5, 1.9999999999999998,
    2.0, 10.0, 1000.0, 32767.0, 65535.0, 16777216.0,
    2147483647.0, 4294967295.0,
    281474976710655.0, 9007199254740991.0, 9007199254740992.0,
    9223372036854775807.0,
    18446744073709551615.0, 3.4028234663852886e+38,
    6.805646932770577e+38, 1e+300, 1.7976931348623157e+308
};

constexpr std::size_t k_dict_offsets[13] = {
    0, 2, 5, 6, 10, 14, 20, 22, 25, 26, 28, 31, 31
};
constexpr std::size_t k_dict_sizes[12] = {
    2, 3, 1, 4, 4, 6, 2, 3, 1, 2, 3, 0
};

constexpr std::uint32_t k_mantissa_strategy_cdf[12][5] = {
    {100, 100, 100, 100, 100},  // B0 unused
    {20,  50,  55,  70,  100},  // B1 subnormals
    {20,  50,  55,  70,  100},  // B2 tiny values
    {20,  35,  75,  90,  100},  // B3 small ratios
    {20,  35,  75,  90,  100},  // B4 business ratios
    {25,  45,  70,  90,  100},  // B5 daily business
    {25,  60,  70,  90,  100},  // B6 integer boundary
    {20,  70,  70,  90,  100},  // B7 32-bit int limit
    {20,  70,  70,  90,  100},  // B8 JSON-safe ints
    {20,  70,  70,  90,  100},  // B9 64-bit danger zone
    {20,  80,  80,  90,  100},  // B10 overflow critical
    {100, 100, 100, 100, 100}, // B11 unused
};

constexpr std::size_t k_bucket_count = 12;

} // namespace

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
    next_float64_batch(float_pool.data(), refill_count);
    float_pool_index = 0;
}

void input_generator::next_float64_batch(double* output_buffer, std::size_t size) {
    for (std::size_t index = 0; index < size; ++index) {
        output_buffer[index] = next_float64();
    }
}

double input_generator::next_float64() {
    std::uint32_t roll = static_cast<std::uint32_t>(engine() % 100);

    if (roll < 5) {
        std::uint32_t theme_roll = static_cast<std::uint32_t>(engine() % 100);
        for (std::size_t i = 0; i < k_bucket_count; ++i) {
            if (theme_roll < k_theme_wheel_cdf[i]) {
                current_bucket_ = static_cast<std::uint16_t>(i);
                break;
            }
        }
    } else {
        std::uint32_t markov_roll = static_cast<std::uint32_t>(engine() % 100);
        const auto& row = k_markov_value_cdf[current_bucket_];
        int low = 0;
        int high = 11;
        while (low < high) {
            int mid = (low + high) >> 1;
            if (row[mid] <= markov_roll) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        current_bucket_ = static_cast<std::uint16_t>(low);
    }

    const std::uint16_t bucket_id = current_bucket_;

    std::uint64_t sign_bit = 0;
    if (static_cast<std::uint32_t>(engine() % 100) >= k_sign_positive[bucket_id]) {
        sign_bit = k_sign_mask;
    }

    if (bucket_id == 0 && engine() % 100 < 10) {
        return bits_to_double(sign_bit);
    }

    if (bucket_id == 11) {
        std::uint32_t mode_roll = static_cast<std::uint32_t>(engine() % 100);
        if (mode_roll < 35) {
            return bits_to_double(sign_bit | k_inf_bits);
        }
        if (mode_roll < 70) {
            return bits_to_double(k_nan_bits);
        }
        std::uint64_t nan_payload = (engine() & k_mantissa_mask) | 1ULL;
        return bits_to_double(sign_bit | k_inf_bits | nan_payload);
    }

    std::uint32_t dict_prob = k_bucket_dict_prob[bucket_id];
    if (dict_prob > 0 && static_cast<std::uint32_t>(engine() % 100) < dict_prob) {
        std::size_t offset = k_dict_offsets[bucket_id];
        std::size_t size = k_dict_sizes[bucket_id];
        std::size_t idx = static_cast<std::size_t>(engine()) % size;
        std::uint64_t bits = double_to_bits(k_dict_data[offset + idx]);
        bits = (bits & 0x7FFFFFFFFFFFFFFFULL) | sign_bit;
        return bits_to_double(bits);
    }

    std::uint64_t min_exp = k_bucket_exp_min[bucket_id];
    std::uint64_t max_exp = k_bucket_exp_max[bucket_id];
    std::uint64_t biased_exp = min_exp;
    if (min_exp != max_exp) {
        biased_exp = min_exp + engine() % (max_exp - min_exp + 1);
    }

    std::uint32_t strategy_roll = static_cast<std::uint32_t>(engine() % 100);
    const auto& strat_cdf = k_mantissa_strategy_cdf[bucket_id];
    std::uint64_t mantissa;

    if (strategy_roll < strat_cdf[0]) {
        mantissa = engine() & k_mantissa_mask;
    } else if (strategy_roll < strat_cdf[1]) {
        static constexpr std::uint64_t k_boundary_choices[4] = {
            0x0000000000000000ULL,
            0x000FFFFFFFFFFFFFULL,
            0x0000000000000001ULL,
            0x000FFFFFFFFFFFFEULL
        };
        mantissa = k_boundary_choices[engine() % 4];
    } else if (strategy_roll < strat_cdf[2]) {
        static constexpr std::uint64_t k_dos_choices[4] = {
            0x000AAAAAAAAAAAAAULL,
            0x0005555555555555ULL,
            0x00000000FFFFFFFFULL,
            0x000FFFFF00000000ULL
        };
        mantissa = k_dos_choices[engine() % 4];
    } else if (strategy_roll < strat_cdf[3]) {
        std::uint64_t base = engine() & k_mantissa_mask;
        int shift = static_cast<int>(engine() % 52);
        int bit_count = static_cast<int>(engine() % 8) + 1;
        std::uint64_t mask = (std::uint64_t(1) << bit_count) - 1;
        mantissa = (base ^ (mask << shift)) & k_mantissa_mask;
    } else {
        if (engine() % 2 == 0) {
            mantissa = std::uint64_t(1) << (engine() % 52);
        } else {
            mantissa = (~(std::uint64_t(1) << (engine() % 52))) & k_mantissa_mask;
        }
    }

    return bits_to_double(sign_bit | (biased_exp << 52) | mantissa);
}

std::uint64_t input_generator::double_to_bits(double value) {
    std::uint64_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

double input_generator::bits_to_double(std::uint64_t bits) {
    double value = 0.0;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}
