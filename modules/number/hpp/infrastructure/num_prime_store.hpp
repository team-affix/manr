#ifndef NUM_PRIME_STORE_HPP
#define NUM_PRIME_STORE_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

constexpr uint32_t k_num_default_max_value = 10000000;

// The sieve of the primes up to `max_value`, as far as it has been sieved: the bound sieved so far, which numbers up
// to it are composite, and the primes up to it in order. Nothing is sieved at first (the bound is 1).
struct num_prime_store {
    num_prime_store(uint32_t max_value = k_num_default_max_value);
    uint32_t get_max_value() const;
    uint32_t get_sieved() const;
    bool get_composite(uint32_t number) const;
    size_t get_prime_count() const;
    uint32_t get_prime(size_t index) const;
    // Holds the sieve up to `sieved`: `composites` has one entry per number from 0 to `sieved`.
    void set_sieve(uint32_t sieved, std::vector<bool> composites, std::vector<uint32_t> primes);
private:
    uint32_t max_value_;
    uint32_t sieved_;
    std::vector<bool> composites_;
    std::vector<uint32_t> primes_;
};

#endif
