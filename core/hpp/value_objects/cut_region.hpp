#ifndef CUT_REGION_HPP
#define CUT_REGION_HPP

#include <compare>
#include <vector>
#include "value_objects/node_id.hpp"

// What a cut covers. `interior` is its nodes, each before its children. `edges` is the frontier nodes under the root,
// left to right. `reads_arguments` says the interior holds a leaf; every leaf takes all of its expression's
// arguments as inputs, so such a cut has them all. The cut's inputs are the edges, then, if it reads them, the
// expression's arguments.
struct cut_region {
    std::vector<node_id> interior;
    std::vector<node_id> edges;
    bool reads_arguments;
    auto operator<=>(const cut_region&) const = default;
};

#endif
