#include "infrastructure/record_inliner.hpp"

#include <utility>
#include "debug_assert.hpp"

std::vector<record> record_inliner::inline_records(evaluation& inlined_into, node_id call_node,
                                                   const inlined_call& inlined) const {
    std::vector<record> taken;
    taken.reserve(1 + inlined.erased.size());
    inlined_into.owners.erase(call_node);
    taken.push_back(std::move(inlined_into.records.extract(call_node).mapped()));
    DEBUG_ASSERT(taken.front().evaluations.size() == 1);
    evaluation& callee = *taken.front().evaluations.front();
    for (const auto& [callee_node, copy] : inlined.copied) {
        record moved = std::move(callee.records.extract(callee_node).mapped());
        if (!moved.evaluations.empty()) inlined_into.owners.insert(copy);
        inlined_into.records.emplace(copy, std::move(moved));
    }
    for (const auto& [argument, duplicate] : inlined.duplicated)
        inlined_into.records.emplace(
            duplicate, record{.outputs = inlined_into.records.at(argument).outputs, .steps = 0, .evaluations = {}});
    for (const node_id erased : inlined.erased) {
        inlined_into.owners.erase(erased);
        taken.push_back(std::move(inlined_into.records.extract(erased).mapped()));
    }
    return taken;
}
