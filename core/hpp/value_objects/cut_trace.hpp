#ifndef CUT_TRACE_HPP
#define CUT_TRACE_HPP

#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/function_signature.hpp"

// Everything the trace says about a cut: what it covers, the type of a function that could stand in for it, and a row
// for every invocation of its body that a replacement must agree with. The rows' examples are the data set a
// synthesizer is given. It is stale once anything is written.
struct cut_trace {
    cut traced;
    cut_region region;
    function_signature signature;
    std::vector<cut_row> rows;
};

#endif
