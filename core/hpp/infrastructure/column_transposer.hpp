#ifndef COLUMN_TRANSPOSER_HPP
#define COLUMN_TRANSPOSER_HPP

#include <cstddef>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/example_columns.hpp"
#include "debug_assert.hpp"

// Turns examples held by column into examples held row by row, one per row, in the rows' order: a synthesizer is
// handed rows. The mirror image of the example transposer.
template<typename IReadBit>
struct column_transposer {
    column_transposer(IReadBit& read_bit);
    std::vector<example> transpose_columns(const example_columns& transposed) const;
private:
    IReadBit& read_bit_;
};

#define COLUMN_TRANSPOSER_TEMPLATE template<typename IReadBit>
#define COLUMN_TRANSPOSER column_transposer<IReadBit>

COLUMN_TRANSPOSER_TEMPLATE
COLUMN_TRANSPOSER::column_transposer(IReadBit& read_bit)
    : read_bit_(read_bit) {}

COLUMN_TRANSPOSER_TEMPLATE
std::vector<example> COLUMN_TRANSPOSER::transpose_columns(const example_columns& transposed) const {
    const size_t row_count = transposed.inputs.row_count;
    DEBUG_ASSERT(transposed.output.row_count == row_count);
    std::vector<example> made(row_count, example{.inputs = std::vector<bool>(transposed.inputs.bits.size()),
                                                 .output = false});
    for (size_t row = 0; row < row_count; ++row) {
        for (size_t input = 0; input < transposed.inputs.bits.size(); ++input) {
            DEBUG_ASSERT(transposed.inputs.bits[input].row_count == row_count);
            made[row].inputs[input] = read_bit_.read_bit(transposed.inputs.bits[input], row);
        }
        made[row].output = read_bit_.read_bit(transposed.output, row);
    }
    return made;
}

#undef COLUMN_TRANSPOSER_TEMPLATE
#undef COLUMN_TRANSPOSER

#endif
