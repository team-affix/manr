#ifndef NODE_POSITION_HPP
#define NODE_POSITION_HPP

#include <compare>
#include <cstddef>
#include <memory>

// A node's place in a body's syntax: the position of the call above it, and which of that call's children it is.
// The body's root is no position: a null `std::shared_ptr<const node_position>`. Positions are interned by the node
// position pool, so equal positions are one object, compared by address; a position exists only while something holds
// it.
struct node_position {
    std::shared_ptr<const node_position> parent;
    size_t child_index;
    auto operator<=>(const node_position&) const = default;
};

#endif
