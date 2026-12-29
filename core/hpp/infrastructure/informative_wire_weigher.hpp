#ifndef INFORMATIVE_WIRE_WEIGHER_HPP
#define INFORMATIVE_WIRE_WEIGHER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include "value_objects/bit_column.hpp"

// Weighs candidate wires by how much each tells of an output beyond what some given wires already tell: the rows are
// grouped by the given wires' bits, and a candidate's weight is how much splitting every group by its bits lowers the
// output's entropy, summed over the rows. A wire that settles the output only together with the given ones (the
// carry into a sum, beside the bits summed) weighs much, where one that agrees with the output alone may not. A
// candidate that separates no two rows the given wires leave together and the output tells apart weighs nothing at
// all: it can help no set of wires settle the output.
struct informative_wire_weigher {
    std::vector<std::optional<double>> weigh_wires(const std::vector<const bit_column*>& given,
                                                   const std::vector<const bit_column*>& candidates,
                                                   const bit_column& output) const;
private:
    using mask_t = std::vector<uint64_t>;

    // The entropy of rows of which `zeros` give 0 and `ones` give 1, in bits, times their number.
    static double weigh_entropy(size_t zeros, size_t ones);
};

#endif
