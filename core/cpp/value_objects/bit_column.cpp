#include "value_objects/bit_column.hpp"

bit_column bit_column::pack(const std::vector<bool>& bits) {
    bit_column packed{.row_count = bits.size(), .words = std::vector<uint64_t>((bits.size() + 63) / 64, 0)};
    for (size_t row = 0; row < bits.size(); ++row)
        if (bits[row]) packed.words[row / 64] |= uint64_t{1} << (row % 64);
    return packed;
}

bit_column bit_column::fill(size_t row_count, bool value) {
    bit_column filled{.row_count = row_count,
                      .words = std::vector<uint64_t>((row_count + 63) / 64, value ? ~uint64_t{0} : uint64_t{0})};
    const size_t used = row_count % 64;
    if (value && used != 0) filled.words.back() &= (uint64_t{1} << used) - 1;
    return filled;
}
