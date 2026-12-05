#ifndef POSITION_HPP
#define POSITION_HPP

#include <compare>
#include <cstddef>
#include <memory>

// A place in a body's syntax: the child index taken at the last call on the way down from the body's root, and the
// position of that call. The body's root is no position: a null `std::shared_ptr<const position>`. Positions that
// share a prefix share its memory, and a prefix lives as long as some position under it does. Positions compare by
// their indices from the root, never by address, in lexicographic order: a prefix sorts before every position under
// it, so the positions under one form a contiguous range.
struct position {
    position(std::shared_ptr<const position> parent, size_t child_index);

    std::shared_ptr<const position> parent;
    size_t child_index;

    std::strong_ordering operator<=>(const position& other) const;
    bool operator==(const position& other) const;
};

#endif
