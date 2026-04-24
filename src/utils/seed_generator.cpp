#include "utils/seed_generator.h"

seed_generator::seed_generator(std::uint64_t seed)
    : engine(seed) {}

std::uint64_t seed_generator::next_seed() {
    return engine();
}
