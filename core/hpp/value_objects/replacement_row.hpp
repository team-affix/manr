#ifndef REPLACEMENT_ROW_HPP
#define REPLACEMENT_ROW_HPP

#include "value_objects/evaluation.hpp"

// What a replacement does to one evaluation of the cut's expression: the trace record it is under, whose steps change,
// and the record of the candidate's call there, which takes the place of the cut's records.
struct replacement_row {
    ::evaluation* evaluation;
    const record* trace_record;
    record call;
};

#endif
