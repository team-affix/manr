#include "infrastructure/column_transposer.hpp"
#include <cstddef>
#include "debug_assert.hpp"

std::vector<example> column_transposer::transpose_columns(const example_columns& transposed) const {
    const size_t row_count = transposed.inputs.row_count;
    DEBUG_ASSERT(transposed.output.size() == row_count);
    std::vector<example> made(row_count, example{.inputs = std::vector<bool>(transposed.inputs.bits.size()),
                                                 .output = false});
    for (size_t row = 0; row < row_count; ++row) {
        for (size_t input = 0; input < transposed.inputs.bits.size(); ++input) {
            DEBUG_ASSERT(transposed.inputs.bits[input].size() == row_count);
            made[row].inputs[input] = transposed.inputs.bits[input][row];
        }
        made[row].output = transposed.output[row];
    }
    return made;
}
