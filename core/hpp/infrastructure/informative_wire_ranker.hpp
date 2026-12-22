#ifndef INFORMATIVE_WIRE_RANKER_HPP
#define INFORMATIVE_WIRE_RANKER_HPP

#include <cstddef>
#include <cstdint>
#include <vector>
#include "value_objects/bit_column.hpp"

// Ranks candidate wires by how much each tells of an output beyond what some given wires already tell: the rows are
// grouped by the given wires' bits, and a candidate's score is how much splitting every group by its bits lowers the
// output's entropy, summed over the rows. A wire that settles the output only together with the given ones (the
// carry into a sum, beside the bits summed) scores high, where one that agrees with the output alone may not. Gives
// the indices of the best, as many as asked for, best first; ties keep the candidates' order.
struct informative_wire_ranker {
    std::vector<size_t> rank_wires(const std::vector<const bit_column*>& given,
                                   const std::vector<const bit_column*>& candidates, const bit_column& output,
                                   size_t count) const;
private:
    using mask_t = std::vector<uint64_t>;

    // The entropy of rows of which `zeros` give 0 and `ones` give 1, in bits, times their number.
    static double weigh_entropy(size_t zeros, size_t ones);
};

#endif
