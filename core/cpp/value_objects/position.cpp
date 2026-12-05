#include "value_objects/position.hpp"

position position::child(size_t index) const {
    const size_t depth = last == nullptr ? 1 : last->depth + 1;
    return position{.last = std::make_shared<const step>(step{.parent = last, .index = index, .depth = depth})};
}

std::strong_ordering position::operator<=>(const position& other) const {
    const step* mine = last.get();
    const step* theirs = other.last.get();
    const size_t my_depth = mine == nullptr ? 0 : mine->depth;
    const size_t their_depth = theirs == nullptr ? 0 : theirs->depth;
    for (size_t depth = my_depth; depth > their_depth; --depth)
        mine = mine->parent.get();
    for (size_t depth = their_depth; depth > my_depth; --depth)
        theirs = theirs->parent.get();

    // Walk both up in step; the topmost differing pair decides. A shared prefix ends the walk early.
    std::strong_ordering topmost = std::strong_ordering::equal;
    while (mine != theirs) {
        if (mine->index != theirs->index) topmost = mine->index <=> theirs->index;
        mine = mine->parent.get();
        theirs = theirs->parent.get();
    }
    if (topmost != std::strong_ordering::equal) return topmost;
    return my_depth <=> their_depth;
}

bool position::operator==(const position& other) const {
    return (*this <=> other) == std::strong_ordering::equal;
}
