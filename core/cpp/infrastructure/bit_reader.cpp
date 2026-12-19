#include "infrastructure/bit_reader.hpp"
#include "debug_assert.hpp"

bool bit_reader::read_bit(const bit_column& column, size_t row) const {
    DEBUG_ASSERT(row < column.row_count);
    return ((column.words[row / 64] >> (row % 64)) & 1) == 1;
}
