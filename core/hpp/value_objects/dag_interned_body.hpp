#ifndef DAG_INTERNED_BODY_HPP
#define DAG_INTERNED_BODY_HPP

#include <compare>
#include <utility>
#include <vector>
#include "value_objects/node_id.hpp"

// What interning a body into an expression did: the node its root became, and the nodes it created, each as the pair
// of the body's node and the new node, children before parents. A body node that became an existing node made none.
struct dag_interned_body {
    node_id root;
    std::vector<std::pair<node_id, node_id>> created;
    auto operator<=>(const dag_interned_body&) const = default;
};

#endif
