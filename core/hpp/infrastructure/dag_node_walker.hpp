#ifndef DAG_NODE_WALKER_HPP
#define DAG_NODE_WALKER_HPP

#include <cstddef>
#include <limits>
#include <unordered_set>
#include "value_objects/dag_walk.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// How many nodes a walk goes through before it stops, unless the caller says otherwise: all of them.
inline constexpr size_t k_core_default_walk_limit = std::numeric_limits<size_t>::max();

// Walks shared syntax down from a node, left to right, visiting each node once however many paths reach it, so a walk
// costs the distinct nodes it meets: it goes through every node it meets but the `stops`, which it records and does
// not go below, and goes through no more than `limit` nodes. The one reader that knows a node can have several
// parents.
struct dag_node_walker {
    dag_walk walk_nodes(const expression& e, node_id root, const std::unordered_set<node_id>& stops,
                        size_t limit = k_core_default_walk_limit) const;
private:
    using set_t = std::unordered_set<node_id>;

    void visit_node(const expression& e, node_id id, const set_t& stops, size_t limit, set_t& visited,
                    dag_walk& walked) const;
};

#endif
