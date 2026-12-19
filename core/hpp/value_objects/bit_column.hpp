#ifndef BIT_COLUMN_HPP
#define BIT_COLUMN_HPP

#include <compare>
#include <cstddef>
#include <cstdint>
#include <vector>

// One bit for each of `row_count` rows, packed 64 to a word: row `r` is bit `r % 64` of word `r / 64`. The bits past
// the last row are always clear, so two columns of the same bits are equal word for word, and an operation on whole
// words (and, or, xor) gives every row at once. A negation must clear them again.
struct bit_column {
    size_t row_count;
    std::vector<uint64_t> words;
    auto operator<=>(const bit_column&) const = default;

    // The column of these bits, one per row.
    static bit_column pack(const std::vector<bool>& bits);
    // The column of `row_count` rows, every one `value`.
    static bit_column fill(size_t row_count, bool value);
};

#endif
