#ifndef DAG_USAGE_HPP
#define DAG_USAGE_HPP

#include <compare>
#include <cstddef>
#include <optional>
#include "value_objects/node_id.hpp"

// One edge into a node of shared syntax: slot `slot` of the children of the call node `parent`, or, with no parent,
// root slot `slot` of the expression. A node is used once for each edge into it, so a node read twice by one parent
// has two usages.
struct dag_usage {
    std::optional<node_id> parent;
    size_t slot;
    auto operator<=>(const dag_usage&) const = default;
};

#endif
