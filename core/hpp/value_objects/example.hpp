#ifndef EXAMPLE_HPP
#define EXAMPLE_HPP

#include <compare>
#include <vector>

// One row a function of one bit must fit: input bits, and the bit they must give. A cut's rows and a synthesizer's
// data are vectors of these.
struct example {
    std::vector<bool> inputs;
    bool output;
    auto operator<=>(const example&) const = default;
};

#endif
