#ifndef NUM_SIEVE_EXTENDER_HPP
#define NUM_SIEVE_EXTENDER_HPP

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

// Extends the sieve of the primes to `bound`: sieves every number up to it again, lists the primes in order, and
// stores both. The finders choose the bound (doubling, so a run of growing queries costs linear time overall).
template<typename ISetSieve>
struct num_sieve_extender {
    num_sieve_extender(ISetSieve& set_sieve);
    void extend(uint32_t bound);
private:
    ISetSieve& set_sieve_;
};

#define NUM_SIEVE_EXTENDER_TEMPLATE template<typename ISetSieve>
#define NUM_SIEVE_EXTENDER          num_sieve_extender<ISetSieve>

NUM_SIEVE_EXTENDER_TEMPLATE NUM_SIEVE_EXTENDER::num_sieve_extender(ISetSieve& set_sieve)
    : set_sieve_(set_sieve) {}

NUM_SIEVE_EXTENDER_TEMPLATE void NUM_SIEVE_EXTENDER::extend(uint32_t bound) {
    std::vector<bool> composites(static_cast<size_t>(bound) + 1, false);
    composites[0] = true;
    composites[1] = true;
    for (uint64_t factor = 2; factor * factor <= bound; ++factor) {
        if (composites[factor])
            continue;
        for (uint64_t multiple = factor * factor; multiple <= bound; multiple += factor)
            composites[multiple] = true;
    }
    std::vector<uint32_t> primes;
    for (uint32_t number = 2; number <= bound; ++number) {
        if (composites[number])
            continue;
        primes.push_back(number);
    }
    set_sieve_.set_sieve(bound, std::move(composites), std::move(primes));
}

#undef NUM_SIEVE_EXTENDER
#undef NUM_SIEVE_EXTENDER_TEMPLATE

#endif
