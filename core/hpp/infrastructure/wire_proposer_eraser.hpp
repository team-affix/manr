#ifndef WIRE_PROPOSER_ERASER_HPP
#define WIRE_PROPOSER_ERASER_HPP

#include <vector>
#include "value_objects/node_id.hpp"
#include "value_objects/registered_wire_proposer.hpp"
#include "value_objects/wire_request.hpp"

// Erases a wire proposer's type, so it can be registered: the proposer is kept by address, alive while it is
// registered, and called through a function that knows its type.
template<typename IProposeWires>
struct wire_proposer_eraser {
    registered_wire_proposer erase_proposer(IProposeWires& erased) const;
private:
    static std::vector<std::vector<node_id>> propose_erased(void* proposer, const wire_request& request);
};

#define WIRE_PROPOSER_ERASER_TEMPLATE template<typename IProposeWires>
#define WIRE_PROPOSER_ERASER wire_proposer_eraser<IProposeWires>

WIRE_PROPOSER_ERASER_TEMPLATE
registered_wire_proposer WIRE_PROPOSER_ERASER::erase_proposer(IProposeWires& erased) const {
    return registered_wire_proposer{.proposer = &erased, .propose = &WIRE_PROPOSER_ERASER::propose_erased};
}

WIRE_PROPOSER_ERASER_TEMPLATE
std::vector<std::vector<node_id>> WIRE_PROPOSER_ERASER::propose_erased(void* proposer, const wire_request& request) {
    return static_cast<IProposeWires*>(proposer)->propose_wires(request);
}

#undef WIRE_PROPOSER_ERASER_TEMPLATE
#undef WIRE_PROPOSER_ERASER

#endif
