#ifndef SURVIVOR_FINDER_HPP
#define SURVIVOR_FINDER_HPP

#include <vector>
#include "infrastructure/invocation.hpp"
#include "value_objects/node_id.hpp"

// Finds the invocations that survive the removal of some nodes' records: those not made, directly or not, by a
// record at one of the nodes. Removing a record destroys everything made under it, so a write that takes records out
// must neither read nor change what was made there. Node IDs are unique across bodies, so the nodes alone name the
// records.
struct survivor_finder {
    std::vector<invocation*> find_survivors(const std::vector<invocation*>& invocations,
                                            const std::vector<node_id>& removed_nodes) const;
};

#endif
