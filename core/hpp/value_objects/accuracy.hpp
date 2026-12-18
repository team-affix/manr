#ifndef ACCURACY_HPP
#define ACCURACY_HPP

#include <compare>
#include <cstddef>
#include <vector>

// How much of some samples a model gives right: the share of output bits, the share of samples whose every output bit
// is right, how many output bits each sample has wrong, and how many samples each output bit is wrong on.
struct accuracy {
    double bits;
    double rows;
    std::vector<size_t> wrong_bits_by_row;
    std::vector<size_t> wrong_rows_by_bit;
    auto operator<=>(const accuracy&) const = default;
};

#endif
