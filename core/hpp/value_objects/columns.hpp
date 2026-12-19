#ifndef COLUMNS_HPP
#define COLUMNS_HPP

#include <compare>
#include <cstddef>
#include <vector>
#include "value_objects/bit_column.hpp"

// The bits of several inputs over the same rows, one packed column per input, each `row_count` long: row `row` of
// column `input` is what that input was on that row. Rows are held this way, never one by one, so that everything evaluated
// on many rows is evaluated once for all of them; `row_count` says how many rows there are when there is no column.
struct columns {
    size_t row_count;
    std::vector<bit_column> bits;
    auto operator<=>(const columns&) const = default;
};

#endif
