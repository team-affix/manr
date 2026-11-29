#ifndef POLY_INTEGER_ROOT_FINDER_HPP
#define POLY_INTEGER_ROOT_FINDER_HPP

#include <cstdint>
#include <optional>
#include "value_objects/integer.hpp"

// The exact integer n-th root of a nonzero value, if it has one (negative for a negative value and odd n), by
// bisection on [1, 2^(bits / n + 1)]. Nothing for zero or a negative value under an even n.
struct poly_integer_root_finder {
    std::optional<integer> find_integer_root(const integer& value, uint32_t degree) const;
};

#endif
