#ifndef CUT_ROW_READER_HPP
#define CUT_ROW_READER_HPP

#include <vector>
#include "infrastructure/invocation.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/cut_row.hpp"

// Reads a cut's rows off invocations of its body: what the cut saw and gave in each, the steps its interior took, and
// the invocation at the top of the calls that led to it. An invocation made, directly or not, by the cut's interior
// in another invocation of the same body is skipped: replacing the cut removes it.
struct cut_row_reader {
    std::vector<cut_row> read_rows(const cut& read, const cut_region& region,
                                   const std::vector<invocation*>& invocations) const;
};

#endif
