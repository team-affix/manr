#include "infrastructure/wire_proposer_registry.hpp"
#include <utility>

wire_proposer_registry::wire_proposer_registry(std::vector<registered_wire_proposer> proposers)
    : proposers_(std::move(proposers)) {}

void wire_proposer_registry::add_proposer(registered_wire_proposer added) {
    proposers_.push_back(added);
}

const std::vector<registered_wire_proposer>& wire_proposer_registry::get_proposers() const {
    return proposers_;
}
