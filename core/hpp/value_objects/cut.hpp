#ifndef CUT_HPP
#define CUT_HPP

#include <compare>
#include <vector>
#include "value_objects/function_definition.hpp"
#include "value_objects/position.hpp"

// A connected set of nodes within one body, named by positions from the body's root, never by nodes: everything under
// `root`, `root` included, stopping at each `frontier` position, which stays outside. The edge into each frontier
// position is severed and is one of the cut's explicit inputs.
struct cut {
    const function_definition* body;
    position root;
    std::vector<position> frontier;
    auto operator<=>(const cut&) const = default;
};

#endif
