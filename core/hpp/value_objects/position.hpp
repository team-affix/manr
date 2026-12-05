#ifndef POSITION_HPP
#define POSITION_HPP

#include <compare>
#include <cstddef>
#include <vector>

// A place in a body's syntax: the child index taken at each call on the way down from the body's root. Empty is the
// root itself. Two occurrences of one shared node are two positions.
struct position {
    std::vector<size_t> steps;
    auto operator<=>(const position&) const = default;
};

#endif
