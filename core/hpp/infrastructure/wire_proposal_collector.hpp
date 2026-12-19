#ifndef WIRE_PROPOSAL_COLLECTOR_HPP
#define WIRE_PROPOSAL_COLLECTOR_HPP

#include <utility>
#include <vector>
#include "value_objects/node_id.hpp"
#include "value_objects/registered_wire_proposer.hpp"
#include "value_objects/wire_request.hpp"

// Collects the sets of wires every registered proposer proposes for one cut, in the order they were registered.
template<typename IGetWireProposers>
struct wire_proposal_collector {
    wire_proposal_collector(IGetWireProposers& get_wire_proposers);
    std::vector<std::vector<node_id>> collect_proposals(const wire_request& request) const;
private:
    IGetWireProposers& get_wire_proposers_;
};

#define WIRE_PROPOSAL_COLLECTOR_TEMPLATE template<typename IGetWireProposers>
#define WIRE_PROPOSAL_COLLECTOR wire_proposal_collector<IGetWireProposers>

WIRE_PROPOSAL_COLLECTOR_TEMPLATE
WIRE_PROPOSAL_COLLECTOR::wire_proposal_collector(IGetWireProposers& get_wire_proposers)
    : get_wire_proposers_(get_wire_proposers) {}

WIRE_PROPOSAL_COLLECTOR_TEMPLATE
std::vector<std::vector<node_id>> WIRE_PROPOSAL_COLLECTOR::collect_proposals(const wire_request& request) const {
    std::vector<std::vector<node_id>> proposals;
    for (const registered_wire_proposer& registered : get_wire_proposers_.get_proposers()) {
        std::vector<std::vector<node_id>> made = registered.propose(registered.proposer, request);
        for (std::vector<node_id>& proposed : made)
            proposals.push_back(std::move(proposed));
    }
    return proposals;
}

#undef WIRE_PROPOSAL_COLLECTOR_TEMPLATE
#undef WIRE_PROPOSAL_COLLECTOR

#endif
