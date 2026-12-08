#ifndef EXPRESSION_HPP
#define EXPRESSION_HPP

#include <compare>
#include <map>
#include <vector>
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

struct type;

// The syntax of one function: the types of its parameters and a tree of nodes under `root`. A node's parent is not
// stored; it is the one node that lists it as a child. Its address is the function's identity.
struct expression {
    std::vector<const type*> parameter_types;
    node_id root;
    std::map<node_id, node> nodes;
    auto operator<=>(const expression&) const = default;
};

#endif
