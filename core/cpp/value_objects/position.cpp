#include "value_objects/position.hpp"

#include <utility>

position::position(std::shared_ptr<const position> parent, size_t child_index)
    : parent(std::move(parent))
    , child_index(child_index) {}

std::strong_ordering position::operator<=>(const position& other) const {
    size_t my_depth = 0;
    for (const position* at = this; at != nullptr; at = at->parent.get())
        ++my_depth;
    size_t their_depth = 0;
    for (const position* at = &other; at != nullptr; at = at->parent.get())
        ++their_depth;

    const position* mine = this;
    const position* theirs = &other;
    for (size_t depth = my_depth; depth > their_depth; --depth)
        mine = mine->parent.get();
    for (size_t depth = their_depth; depth > my_depth; --depth)
        theirs = theirs->parent.get();

    // Walk both up together; the topmost differing pair decides. A shared prefix ends the walk early.
    std::strong_ordering topmost = std::strong_ordering::equal;
    while (mine != theirs) {
        if (mine->child_index != theirs->child_index) topmost = mine->child_index <=> theirs->child_index;
        mine = mine->parent.get();
        theirs = theirs->parent.get();
    }
    if (topmost != std::strong_ordering::equal) return topmost;
    return my_depth <=> their_depth;
}

bool position::operator==(const position& other) const {
    return (*this <=> other) == std::strong_ordering::equal;
}
