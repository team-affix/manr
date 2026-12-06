#ifndef CUT_REPLACEMENT_HPP
#define CUT_REPLACEMENT_HPP

#include <memory>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/replacement_row.hpp"

// A replacement shown to hold and ready to be written: the cut, the candidate that stands in for it, and a row for
// every invocation of the cut's body that survives. A row made inside another row's call comes after it. It owns what
// the candidate's calls made, so dropping it leaves nothing behind. It is stale once anything else is written.
struct cut_replacement {
    cut replaced;
    cut_region region;
    std::shared_ptr<const function_definition> candidate;
    std::vector<replacement_row> rows;
};

#endif
