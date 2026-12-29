#ifndef COLUMN_GROUPER_HPP
#define COLUMN_GROUPER_HPP

#include <cstddef>
#include <vector>
#include "value_objects/bit_column.hpp"

// Groups columns that tell the same of anything: a column, every column equal to it and every column that is its
// negation, which split any rows the same way. Gives, for each column, the index of the first column of its group.
struct column_grouper {
    std::vector<size_t> group_columns(const std::vector<bit_column>& columns) const;
};

#endif
