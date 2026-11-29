#ifndef NUM_PRIMALITY_FINDER_HPP
#define NUM_PRIMALITY_FINDER_HPP

#include <algorithm>
#include <cstdint>
#include <optional>
#include "value_objects/integer.hpp"

// Finds whether a value is prime, extending the sieve (doubling, or to the value when that is further) when the value
// is past it. Below 2 nothing is prime. No answer past the sieve's `max_value`.
template<typename IGetMaxValue, typename IGetSieved, typename IExtend, typename IGetComposite>
struct num_primality_finder {
    num_primality_finder(IGetMaxValue& get_max_value,
                         IGetSieved& get_sieved,
                         IExtend& extend,
                         IGetComposite& get_composite);
    std::optional<bool> find_primality(const integer& value);
private:
    IGetMaxValue& get_max_value_;
    IGetSieved& get_sieved_;
    IExtend& extend_;
    IGetComposite& get_composite_;
};

#define NUM_PRIMALITY_FINDER_TEMPLATE \
    template<typename IGetMaxValue, typename IGetSieved, typename IExtend, typename IGetComposite>
#define NUM_PRIMALITY_FINDER num_primality_finder<IGetMaxValue, IGetSieved, IExtend, IGetComposite>

NUM_PRIMALITY_FINDER_TEMPLATE NUM_PRIMALITY_FINDER::num_primality_finder(IGetMaxValue& get_max_value,
                                                                         IGetSieved& get_sieved,
                                                                         IExtend& extend,
                                                                         IGetComposite& get_composite)
    : get_max_value_(get_max_value)
    , get_sieved_(get_sieved)
    , extend_(extend)
    , get_composite_(get_composite) {}

NUM_PRIMALITY_FINDER_TEMPLATE std::optional<bool> NUM_PRIMALITY_FINDER::find_primality(const integer& value) {
    if (value < 2)
        return false;
    const uint32_t max_value = get_max_value_.get_max_value();
    if (value > max_value)
        return std::nullopt;
    const uint32_t number = value.convert_to<uint32_t>();
    const uint32_t sieved = get_sieved_.get_sieved();
    if (number > sieved)
        extend_.extend(std::min<uint64_t>(std::max<uint64_t>(number, static_cast<uint64_t>(sieved) * 2), max_value));
    return !get_composite_.get_composite(number);
}

#undef NUM_PRIMALITY_FINDER
#undef NUM_PRIMALITY_FINDER_TEMPLATE

#endif
