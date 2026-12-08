#ifndef TRACED_CUT_HPP
#define TRACED_CUT_HPP

#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/function_signature.hpp"

// A cut and what the trace says about it: what it covers, the type of a function that could stand in for it, and a
// row for every evaluation of its expression that a replacement must agree with. The rows' examples are the data set
// a synthesizer is given. It is stale once anything is written.
struct traced_cut {
    ::cut cut;
    cut_region region;
    function_signature signature;
    std::vector<cut_row> rows;
};

#endif
