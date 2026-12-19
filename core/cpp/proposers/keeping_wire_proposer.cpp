#include "proposers/keeping_wire_proposer.hpp"

std::vector<std::vector<node_id>> keeping_wire_proposer::propose_wires(const wire_request& request) const {
    return {*request.current};
}
