#ifndef DAG_WRITTEN_BODY_HPP
#define DAG_WRITTEN_BODY_HPP

#include <compare>
#include <utility>
#include <vector>
#include "value_objects/node_id.hpp"

// What writing a body into an expression did: the node its root became, and the nodes it made, each as the pair of
// the body's node and the new node, children before parents. A body param that stands for an existing node made none.
struct dag_written_body {
    node_id root;
    std::vector<std::pair<node_id, node_id>> created;
    auto operator<=>(const dag_written_body&) const = default;
};

#endif
