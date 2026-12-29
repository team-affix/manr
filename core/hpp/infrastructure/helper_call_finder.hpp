#ifndef HELPER_CALL_FINDER_HPP
#define HELPER_CALL_FINDER_HPP

#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Finds the call a node makes of a helper, a definition with an expression of its own: null if the node is a param or
// calls a primitive.
struct helper_call_finder {
    helper_call_finder();
    const node::call* find_helper_call(const expression& e, node_id id) const;
};

#endif
