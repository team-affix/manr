#ifndef EXAMPLE_COLUMNS_HPP
#define EXAMPLE_COLUMNS_HPP

#include <compare>
#include "value_objects/bit_column.hpp"
#include "value_objects/columns.hpp"

// Examples held by column: the inputs of every row, and the bit each row must give, one per row.
struct example_columns {
    columns inputs;
    bit_column output;
    auto operator<=>(const example_columns&) const = default;
};

#endif
