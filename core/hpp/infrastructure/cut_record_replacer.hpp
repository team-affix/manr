#ifndef CUT_RECORD_REPLACER_HPP
#define CUT_RECORD_REPLACER_HPP

#include <vector>
#include "infrastructure/invocation.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/planted_call.hpp"
#include "value_objects/record.hpp"

// Replaces a cut's records in one invocation of its body, after its syntax was replaced: the interior's records are
// taken out, the new param nodes get the invocation's arguments, and the call node gets the call's record. The taken
// records are returned in the interior's order, with everything they own; nothing is destroyed here.
struct cut_record_replacer {
    std::vector<record> replace_records(invocation& row, const cut_region& region, const planted_call& planted,
                                        record call_record) const;
};

#endif
