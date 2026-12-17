#ifndef DAG_WRITE_PLAN_HPP
#define DAG_WRITE_PLAN_HPP

#include <compare>
#include <cstddef>
#include <vector>
#include "value_objects/node_id.hpp"

// What writing a candidate in a cut's place would do, found without writing: how many nodes it adds (the candidate's
// nodes that do not exist yet), the nodes it frees (left with no usage), and the existing nodes the candidate's own
// nodes would be (reused). The nodes saved are the freed less the added.
struct dag_write_plan {
    size_t added;
    std::vector<node_id> freed;
    std::vector<node_id> reused;
    auto operator<=>(const dag_write_plan&) const = default;
};

#endif
