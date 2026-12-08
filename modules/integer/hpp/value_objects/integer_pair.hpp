#ifndef INTEGER_PAIR_HPP
#define INTEGER_PAIR_HPP

#include "value_objects/integer.hpp"

// Two integers: the state a loop carries from one step to the next (Euclid's remainder pair, Fibonacci's last two).
struct integer_pair {
    integer first;
    integer second;
    bool operator==(const integer_pair&) const = default;
};

#endif
