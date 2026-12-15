#ifndef EXPRESSION_HPP
#define EXPRESSION_HPP

#include <compare>
#include <cstddef>
#include <map>
#include <vector>
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// The syntax of one function: how many bits it takes and a tree of nodes under each of its `roots`, one tree per bit
// it gives. A helper gives one bit, so it has one root; a model gives one bit per output, so it has one root for each,
// and its trees share the helpers they call. A node's parent is not stored; it is the one node that lists it as a
// child. Its address is the function's identity.
struct expression {
    size_t parameter_count;
    std::vector<node_id> roots;
    std::map<node_id, node> nodes;
    auto operator<=>(const expression&) const = default;
};

#endif
