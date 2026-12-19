#ifndef BIT_READER_HPP
#define BIT_READER_HPP

#include <cstddef>
#include "value_objects/bit_column.hpp"

// Reads the bit one row of a column holds.
struct bit_reader {
    bool read_bit(const bit_column& column, size_t row) const;
};

#endif
