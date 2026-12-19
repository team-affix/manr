#ifndef REGISTERED_WIRE_PROPOSER_HPP
#define REGISTERED_WIRE_PROPOSER_HPP

#include <compare>
#include <vector>
#include "value_objects/node_id.hpp"
#include "value_objects/wire_request.hpp"

// A wire proposer whatever its type: the proposer, which its owner keeps alive, and the function that calls its
// `propose_wires` on it. What a solving session registers, so the proposers it asks are chosen at runtime.
struct registered_wire_proposer {
    using propose_t = std::vector<std::vector<node_id>> (*)(void* proposer, const wire_request& request);

    void* proposer;
    propose_t propose;
    auto operator<=>(const registered_wire_proposer&) const = default;
};

#endif
