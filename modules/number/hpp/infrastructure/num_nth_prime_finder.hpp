#ifndef NUM_NTH_PRIME_FINDER_HPP
#define NUM_NTH_PRIME_FINDER_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include "value_objects/integer.hpp"

constexpr uint64_t k_num_min_sieve_growth = 64;

// Finds the n-th prime, from 0 (`2` at index 0), extending the sieve (doubling, and by at least
// `k_num_min_sieve_growth`) until it lists that many primes. No answer for a negative index, or when the n-th prime
// is past the sieve's `max_value`.
template<typename IGetPrimeCount, typename IGetSieved, typename IGetMaxValue, typename IExtend, typename IGetPrime>
struct num_nth_prime_finder {
    num_nth_prime_finder(IGetPrimeCount& get_prime_count,
                         IGetSieved& get_sieved,
                         IGetMaxValue& get_max_value,
                         IExtend& extend,
                         IGetPrime& get_prime);
    std::optional<integer> find_nth_prime(const integer& index);
private:
    IGetPrimeCount& get_prime_count_;
    IGetSieved& get_sieved_;
    IGetMaxValue& get_max_value_;
    IExtend& extend_;
    IGetPrime& get_prime_;
};

#define NUM_NTH_PRIME_FINDER_TEMPLATE \
    template<typename IGetPrimeCount, typename IGetSieved, typename IGetMaxValue, typename IExtend, typename IGetPrime>
#define NUM_NTH_PRIME_FINDER num_nth_prime_finder<IGetPrimeCount, IGetSieved, IGetMaxValue, IExtend, IGetPrime>

NUM_NTH_PRIME_FINDER_TEMPLATE NUM_NTH_PRIME_FINDER::num_nth_prime_finder(IGetPrimeCount& get_prime_count,
                                                                         IGetSieved& get_sieved,
                                                                         IGetMaxValue& get_max_value,
                                                                         IExtend& extend,
                                                                         IGetPrime& get_prime)
    : get_prime_count_(get_prime_count)
    , get_sieved_(get_sieved)
    , get_max_value_(get_max_value)
    , extend_(extend)
    , get_prime_(get_prime) {}

NUM_NTH_PRIME_FINDER_TEMPLATE std::optional<integer> NUM_NTH_PRIME_FINDER::find_nth_prime(const integer& index) {
    if (index < 0)
        return std::nullopt;
    const uint32_t max_value = get_max_value_.get_max_value();
    while (get_prime_count_.get_prime_count() <= index && get_sieved_.get_sieved() < max_value)
        extend_.extend(std::min<uint64_t>(
            static_cast<uint64_t>(get_sieved_.get_sieved()) * 2 + k_num_min_sieve_growth, max_value));
    if (get_prime_count_.get_prime_count() <= index)
        return std::nullopt;
    return integer(get_prime_.get_prime(index.convert_to<size_t>()));
}

#undef NUM_NTH_PRIME_FINDER
#undef NUM_NTH_PRIME_FINDER_TEMPLATE

#endif
