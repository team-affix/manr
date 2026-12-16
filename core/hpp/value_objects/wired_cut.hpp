#ifndef WIRED_CUT_HPP
#define WIRED_CUT_HPP

#include <cstddef>
#include <vector>
#include "value_objects/cut.hpp"

// A cut and one way of wiring it in another cut's place: for each of its inputs, the other cut's input it is handed.
struct wired_cut {
    ::cut cut;
    std::vector<size_t> wiring;
    auto operator<=>(const wired_cut&) const = default;
};

#endif
