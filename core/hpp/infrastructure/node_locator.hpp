#ifndef NODE_LOCATOR_HPP
#define NODE_LOCATOR_HPP

#include <memory>
#include "value_objects/node.hpp"
#include "value_objects/node_position.hpp"

// Finds the node at a position under `e`, following one child index per step.
struct node_locator {
    const node* locate(const node* e, const std::shared_ptr<const node_position>& at) const;
private:
    static const node* locate_position(const node* e, const node_position* at);
};

#endif
