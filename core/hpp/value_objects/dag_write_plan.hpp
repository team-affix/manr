#ifndef DAG_WRITE_PLAN_HPP
#define DAG_WRITE_PLAN_HPP

#include <compare>
#include <cstddef>
#include <vector>
#include "value_objects/node_id.hpp"

// What a write in shared syntax would do, found without writing: how many nodes it adds to the expression written
// (the candidate's nodes that do not exist yet), the nodes of that expression it frees (left with no usage), the
// existing nodes the candidate's own nodes would be (reused), and the nodes of the helpers it brings (reached for the
// first time) and of those it frees (reached no more). The nodes saved are the freed less the added, both counted with
// the helpers'.
struct dag_write_plan {
    size_t added;
    std::vector<node_id> freed;
    std::vector<node_id> reused;
    size_t helper_nodes_added;
    size_t helper_nodes_freed;
    auto operator<=>(const dag_write_plan&) const = default;
};

#endif
