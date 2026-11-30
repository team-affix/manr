#ifndef ARITH_SAMPLE_HPP
#define ARITH_SAMPLE_HPP

#include <compare>
#include "value_objects/integer.hpp"

// One observation: the input and the output.
struct arith_sample {
    integer input;
    integer output;
    auto operator<=>(const arith_sample&) const = default;
};

#endif
