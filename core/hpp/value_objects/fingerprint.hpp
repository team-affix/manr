#ifndef FINGERPRINT_HPP
#define FINGERPRINT_HPP

#include <cstddef>
#include <vector>

// What a function does, whatever order it takes its inputs in: `order` is the inputs it depends on, sorted by how
// they bear on its output, and `table` is its output on every assignment of those inputs, the inputs it ignores
// false, the first of `order` the lowest bit of an assignment's place. Two functions with equal tables are equal once
// each one's inputs are put in its order.
struct fingerprint {
    std::vector<bool> table;
    std::vector<size_t> order;
    auto operator<=>(const fingerprint&) const = default;
};

#endif
