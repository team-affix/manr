#ifndef COLUMN_TRANSPOSER_HPP
#define COLUMN_TRANSPOSER_HPP

#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/example_columns.hpp"

// Turns examples held by column into examples held row by row, one per row, in the rows' order: a synthesizer is
// handed rows. The mirror image of the example transposer.
struct column_transposer {
    std::vector<example> transpose_columns(const example_columns& transposed) const;
};

#endif
