#ifndef CUT_ROW_HPP
#define CUT_ROW_HPP

#include <cstddef>
#include "value_objects/example.hpp"

struct invocation;

// What one invocation of a cut's body says about the cut: the inputs the cut saw there and the output it gave, and
// the steps its interior took, which a replacement gets back.
struct cut_row {
    invocation* row;
    example seen;
    size_t freed_steps;
};

#endif
