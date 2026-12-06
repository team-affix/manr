#include "infrastructure/survivor_finder.hpp"

#include <unordered_set>
#include "value_objects/call_site.hpp"

std::vector<invocation*> survivor_finder::find_survivors(const std::vector<invocation*>& invocations,
                                                         const std::vector<node_id>& removed_nodes) const {
    const std::unordered_set<node_id> removed(removed_nodes.begin(), removed_nodes.end());
    std::vector<invocation*> survivors;
    for (invocation* const candidate : invocations) {
        bool destroyed = false;
        for (const invocation* climbed = candidate; !destroyed && climbed->get_site().caller != nullptr;
             climbed = climbed->get_site().caller)
            destroyed = removed.contains(climbed->get_site().node);
        if (!destroyed) survivors.push_back(candidate);
    }
    return survivors;
}
