#ifndef CALL_RECORD_INLINER_HPP
#define CALL_RECORD_INLINER_HPP

#include <vector>
#include "infrastructure/invocation.hpp"
#include "value_objects/inlined_call.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/record.hpp"

// Inlines a call's records in one invocation of the caller, after its syntax was inlined: the callee invocation's
// records move into the invocation under their copies' IDs, each duplicated argument node gets a copy of its
// argument's value, and the call's record and the unread arguments' records are taken out. The taken records are
// returned, the call's first, with everything they still own; nothing is destroyed here.
struct call_record_inliner {
    std::vector<record> inline_records(invocation& row, node_id call_node, const inlined_call& inlined) const;
};

#endif
