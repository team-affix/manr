#include "infrastructure/num_prime_store.hpp"
#include <utility>

num_prime_store::num_prime_store(uint32_t max_value)
    : max_value_(max_value)
    , sieved_(1)
    , composites_(2, true)
    , primes_() {}

uint32_t num_prime_store::get_max_value() const {
    return max_value_;
}

uint32_t num_prime_store::get_sieved() const {
    return sieved_;
}

bool num_prime_store::get_composite(uint32_t number) const {
    return composites_[number];
}

size_t num_prime_store::get_prime_count() const {
    return primes_.size();
}

uint32_t num_prime_store::get_prime(size_t index) const {
    return primes_[index];
}

void num_prime_store::set_sieve(uint32_t sieved, std::vector<bool> composites, std::vector<uint32_t> primes) {
    sieved_ = sieved;
    composites_ = std::move(composites);
    primes_ = std::move(primes);
}
