#ifndef CUT_ROW_HPP
#define CUT_ROW_HPP

#include <cstddef>
#include "value_objects/example.hpp"

struct evaluation;
struct record;

// What one evaluation of a cut's expression says about the cut: the trace record it is under, whose budget it
// spends; the inputs the cut saw there and the output it gave; and the steps the cut's interior took there.
struct cut_row {
    ::evaluation* evaluation;
    const record* trace_record;
    ::example example;
    size_t interior_steps;
};

#endif
