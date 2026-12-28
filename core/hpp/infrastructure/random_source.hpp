#ifndef RANDOM_SOURCE_HPP
#define RANDOM_SOURCE_HPP

#include <cstddef>
#include <cstdint>
#include <random>

// Draws random numbers for the search, from a seed, so a run can be repeated. Seeded again, it draws as if new.
struct random_source {
    random_source(uint64_t seed);
    size_t draw(size_t bound);
    void seed(uint64_t seed);
private:
    std::mt19937_64 engine_;
};

#endif
