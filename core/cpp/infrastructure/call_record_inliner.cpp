#include "infrastructure/call_record_inliner.hpp"

#include <utility>
#include "debug_assert.hpp"

std::vector<record> call_record_inliner::inline_records(invocation& row, node_id call_node,
                                                        const inlined_call& inlined) const {
    std::vector<record> taken;
    taken.reserve(1 + inlined.unread.size());
    taken.push_back(row.take_record(call_node));
    DEBUG_ASSERT(taken.front().subcalls.size() == 1);
    invocation& made = *taken.front().subcalls.front();
    for (const auto& [callee_node, copy] : inlined.copied)
        row.place_record(copy, made.take_record(callee_node));
    for (const auto& [argument, duplicate] : inlined.duplicated)
        row.place_record(duplicate, record{.output = row.get_record(argument).output, .steps = 0, .subcalls = {}});
    for (const node_id erased : inlined.unread)
        taken.push_back(row.take_record(erased));
    return taken;
}
