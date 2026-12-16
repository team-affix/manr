#ifndef EXAMPLE_COLUMNS_HPP
#define EXAMPLE_COLUMNS_HPP

#include <compare>
#include <vector>
#include "value_objects/columns.hpp"

// Examples held by column: the inputs of every row, and the bit each row must give, one per row.
struct example_columns {
    columns inputs;
    std::vector<bool> output;
    auto operator<=>(const example_columns&) const = default;
};

#endif
