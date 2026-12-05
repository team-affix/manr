#ifndef POSITION_HPP
#define POSITION_HPP

#include <compare>
#include <cstddef>
#include <memory>

// A place in a body's syntax: the child index taken at each call on the way down from the body's root. Stored as a
// prefix tree: a position is its last step, and each step points to the step before it, so positions that share a
// prefix share its memory, and a prefix lives as long as some position still uses it. The root has no step.
// Positions compare by their steps, never by address, in lexicographic order: a prefix sorts before every position
// under it, so the positions under one form a contiguous range.
struct position {
    struct step {
        std::shared_ptr<const step> parent;
        size_t index;
        size_t depth;
    };

    std::shared_ptr<const step> last;

    position child(size_t index) const;
    std::strong_ordering operator<=>(const position& other) const;
    bool operator==(const position& other) const;
};

#endif
