#include "infrastructure/column_joiner.hpp"
#include <cstddef>

bit_column column_joiner::join_columns(const std::vector<const bit_column*>& parts) const {
    if (parts.size() == 1) return *parts.front();
    std::vector<bool> bits;
    for (const bit_column* const part : parts)
        for (size_t row = 0; row < part->row_count; ++row)
            bits.push_back(((part->words[row / 64] >> (row % 64)) & 1) != 0);
    return bit_column::pack(bits);
}
