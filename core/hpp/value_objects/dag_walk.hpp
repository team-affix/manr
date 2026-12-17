#ifndef DAG_WALK_HPP
#define DAG_WALK_HPP

#include <compare>
#include <vector>
#include "value_objects/node_id.hpp"

// The nodes a walk down shared syntax met, each once however many paths reach it: `inside`, the nodes it went
// through, each before its children, and `stopped`, the nodes it was told to stop at, in the order it first met them.
struct dag_walk {
    std::vector<node_id> inside;
    std::vector<node_id> stopped;
    auto operator<=>(const dag_walk&) const = default;
};

#endif
