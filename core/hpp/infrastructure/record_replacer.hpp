#ifndef RECORD_REPLACER_HPP
#define RECORD_REPLACER_HPP

#include <vector>
#include "value_objects/cut_call.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/evaluation.hpp"

// Replaces a cut's records in one evaluation of its expression, after its syntax was replaced: the interior's
// records are taken out, the new param nodes get the evaluation's arguments, and the call node gets the call's
// record. The taken records are returned in the interior's order, with everything they own.
struct record_replacer {
    std::vector<record> replace_records(evaluation& replaced, const cut_region& region, const cut_call& call,
                                        record call_record) const;
};

#endif
