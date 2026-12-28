#include "infrastructure/random_source.hpp"
#include "debug_assert.hpp"


random_source::random_source(uint64_t seed)
    : engine_(seed) {}

// A number from 0 up to, not including, the bound, each as likely.
size_t random_source::draw(size_t bound) {
    DEBUG_ASSERT(bound > 0);
    return std::uniform_int_distribution<size_t>(0, bound - 1)(engine_);
}

void random_source::seed(uint64_t seed) {
    engine_.seed(seed);
}
