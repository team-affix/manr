#include "infrastructure/example_deduplicator.hpp"
#include <set>


std::vector<example> example_deduplicator::deduplicate(const std::vector<example>& examples) const {
    std::set<std::vector<bool>> seen;
    std::vector<example> kept;
    for (const example& candidate : examples) {
        if (!seen.insert(candidate.inputs).second) continue;
        kept.push_back(candidate);
    }
    return kept;
}
