#ifndef WIRE_PROPOSER_REGISTRY_HPP
#define WIRE_PROPOSER_REGISTRY_HPP

#include <vector>
#include "value_objects/registered_wire_proposer.hpp"

// The wire proposers a solving session asks, in the order they were registered. Every cut asks these same ones.
struct wire_proposer_registry {
    wire_proposer_registry(std::vector<registered_wire_proposer> proposers);
    void add_proposer(registered_wire_proposer added);
    const std::vector<registered_wire_proposer>& get_proposers() const;
private:
    std::vector<registered_wire_proposer> proposers_;
};

#endif
