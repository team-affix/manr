#ifndef NODE_REPLACER_HPP
#define NODE_REPLACER_HPP

#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Puts one node in another's slot: in its parent's children, or as the root. The replaced node stays in the
// expression until the caller erases it.
struct node_replacer {
    void replace_node(expression& e, node_id replaced, node_id replacement) const;
};

#endif
