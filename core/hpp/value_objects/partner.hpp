#ifndef PARTNER_HPP
#define PARTNER_HPP

#include <cstddef>
#include <vector>
#include "value_objects/cut.hpp"

// A cut that does what another does, and how to wire it there: for each of its inputs, the other cut's input it is
// handed.
struct partner {
    ::cut cut;
    std::vector<size_t> wiring;
    auto operator<=>(const partner&) const = default;
};

#endif
