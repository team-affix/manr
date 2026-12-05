#ifndef POSITION_HPP
#define POSITION_HPP

#include <compare>
#include <cstddef>
#include <memory>

// A place in a body's syntax: the position of the call above it, and which of that call's children it is. The body's
// root is no position: a null `std::shared_ptr<const position>`. Positions are interned by the position pool, so equal
// positions are one object, compared by address; a position exists only while something holds it.
struct position {
    std::shared_ptr<const position> parent;
    size_t child_index;
    auto operator<=>(const position&) const = default;
};

#endif
