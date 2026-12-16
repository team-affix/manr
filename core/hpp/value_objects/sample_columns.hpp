#ifndef SAMPLE_COLUMNS_HPP
#define SAMPLE_COLUMNS_HPP

#include <compare>
#include "value_objects/columns.hpp"

// Samples held by column: the input bits of every row, and the output bits each row must give, one column per output.
struct sample_columns {
    columns inputs;
    columns outputs;
    auto operator<=>(const sample_columns&) const = default;
};

#endif
