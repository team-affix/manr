#ifndef PLANTED_CALL_HPP
#define PLANTED_CALL_HPP

#include <compare>
#include <vector>
#include "value_objects/node_id.hpp"

// The call node put where a cut was, and the param nodes made to hand it the body's arguments, one per parameter in
// order; none if the cut did not read them.
struct planted_call {
    node_id call_node;
    std::vector<node_id> param_nodes;
    auto operator<=>(const planted_call&) const = default;
};

#endif
