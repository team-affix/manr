#ifndef CUT_HPP
#define CUT_HPP

#include <compare>
#include <vector>
#include "value_objects/node_id.hpp"

struct body;

// A connected set of nodes within one body: everything under `root`, `root` included, stopping at each `frontier`
// node, which stays outside. The edge into each frontier node is severed and is one of the cut's inputs.
struct cut {
    ::body* body;
    node_id root;
    std::vector<node_id> frontier;
    auto operator<=>(const cut&) const = default;
};

#endif
