#ifndef NEWEST_WIRE_RANKER_HPP
#define NEWEST_WIRE_RANKER_HPP

#include <cstddef>
#include <vector>
#include "value_objects/bit_column.hpp"

// Ranks candidate wires newest first: the last candidate first (candidates come in the order of their IDs), whatever
// their bits. Gives as many indices as asked for.
struct newest_wire_ranker {
    std::vector<size_t> rank_wires(const std::vector<const bit_column*>& given,
                                   const std::vector<const bit_column*>& candidates, const bit_column& output,
                                   size_t count) const;
};

#endif
