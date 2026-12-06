#ifndef CUT_ROW_READER_HPP
#define CUT_ROW_READER_HPP

#include <vector>
#include "infrastructure/invocation.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/cut_row.hpp"

// Reads a cut's rows off invocations of its body, one each: what the cut saw there (the edges' outputs, then, if it
// reads them, the invocation's arguments), what it gave, and the steps its interior took. This is the one place the
// order of a cut's inputs is turned into values.
struct cut_row_reader {
    std::vector<cut_row> read_rows(const cut& read, const cut_region& region,
                                   const std::vector<invocation*>& invocations) const;
};

#endif
