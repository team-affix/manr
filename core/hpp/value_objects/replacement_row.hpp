#ifndef REPLACEMENT_ROW_HPP
#define REPLACEMENT_ROW_HPP

#include <cstddef>
#include "value_objects/record.hpp"

struct invocation;

// What a prepared replacement does to one invocation of the cut's body: the finished record of the candidate's call
// there, and the steps the cut's interior took, which the call record's steps take the place of.
struct replacement_row {
    invocation* row;
    record call_record;
    size_t freed_steps;
};

#endif
