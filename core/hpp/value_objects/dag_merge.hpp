#ifndef DAG_MERGE_HPP
#define DAG_MERGE_HPP

#include <vector>
#include "value_objects/dag_usage.hpp"
#include "value_objects/node_id.hpp"

// A merge of a node into a partner computing the same bits: the node's usages that can be pointed at the partner.
struct dag_merge {
    node_id partner;
    std::vector<dag_usage> usages;
    auto operator<=>(const dag_merge&) const = default;
};

#endif
