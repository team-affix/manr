#ifndef CUT_ROW_DEDUPLICATOR_HPP
#define CUT_ROW_DEDUPLICATOR_HPP

#include <vector>
#include "value_objects/cut_row.hpp"
#include "value_objects/example.hpp"

// Reads what a cut saw as examples, one per distinct input, in the order each input is first seen: the evaluations'
// rows in turn, and in each its data rows in order. A cut inside a helper sees every row of every call, most of them
// repeats, so the repeats are dropped as they are read and never all held at once.
struct cut_row_deduplicator {
    std::vector<example> deduplicate_rows(const std::vector<cut_row>& rows) const;
};

#endif
