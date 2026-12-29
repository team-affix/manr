#ifndef COLUMN_JOINER_HPP
#define COLUMN_JOINER_HPP

#include <vector>
#include "value_objects/bit_column.hpp"

// Joins columns end to end into one: the bits of one column per row of a cut, read as one column over every data row
// the cut sees.
struct column_joiner {
    bit_column join_columns(const std::vector<const bit_column*>& parts) const;
};

#endif
