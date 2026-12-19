#ifndef KEEPING_WIRE_PROPOSER_HPP
#define KEEPING_WIRE_PROPOSER_HPP

#include <vector>
#include "value_objects/node_id.hpp"
#include "value_objects/wire_request.hpp"

// Proposes the cut's current wires, which always suffice: so keeping them is always among the choices.
struct keeping_wire_proposer {
    std::vector<std::vector<node_id>> propose_wires(const wire_request& request) const;
};

#endif
