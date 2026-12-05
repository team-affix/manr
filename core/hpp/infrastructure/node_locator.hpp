#ifndef NODE_LOCATOR_HPP
#define NODE_LOCATOR_HPP

#include "value_objects/node.hpp"
#include "value_objects/position.hpp"

// Finds the node at a position under `e`, following one child index per step.
struct node_locator {
    const node* locate(const node* e, const position& at) const;
private:
    static const node* locate_step(const node* e, const position::step* step);
};

#endif
