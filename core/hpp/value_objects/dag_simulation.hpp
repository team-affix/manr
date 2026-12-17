#ifndef DAG_SIMULATION_HPP
#define DAG_SIMULATION_HPP

#include <compare>
#include <unordered_map>
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// How a write in shared syntax would change the lists, worked out without writing: how many usages each node would
// gain (or lose), and how many calls would reach each expression, for those it touches.
struct dag_simulation {
    std::unordered_map<node_id, long long> usage_changes;
    std::unordered_map<const expression*, long long> callers;
    bool operator==(const dag_simulation&) const = default;
};

#endif
