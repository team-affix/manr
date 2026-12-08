#ifndef RECORD_INLINER_HPP
#define RECORD_INLINER_HPP

#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/inlined_call.hpp"
#include "value_objects/node_id.hpp"

// Inlines a call's records in one evaluation of the caller, after its syntax was inlined: the callee evaluation's
// records move into the evaluation under their copies' IDs, each duplicated argument node gets a copy of its
// argument's value, and the call's record and the unread arguments' records are taken out. The taken records are
// returned, the call's first, with everything they still own.
struct record_inliner {
    std::vector<record> inline_records(evaluation& inlined_into, node_id call_node, const inlined_call& inlined) const;
};

#endif
