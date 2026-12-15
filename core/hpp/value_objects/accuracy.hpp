#ifndef ACCURACY_HPP
#define ACCURACY_HPP

#include <compare>

// How much of some samples a model gives right: the share of output bits, and the share of samples whose every
// output bit is right.
struct accuracy {
    double bits;
    double rows;
    auto operator<=>(const accuracy&) const = default;
};

#endif
