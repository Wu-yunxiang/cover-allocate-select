#pragma once

#include <cstdint>
#include <random>

inline constexpr std::uint64_t k_initial_seed = 0x9E3779B97F4A7C15ULL;

class seed_generator {
public:
    explicit seed_generator(std::uint64_t seed);

    std::uint64_t next_seed();

private:
    std::mt19937_64 engine;
};

inline seed_generator* g_seed_generator = nullptr;
