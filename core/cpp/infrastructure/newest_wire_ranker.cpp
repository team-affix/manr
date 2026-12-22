#include "infrastructure/newest_wire_ranker.hpp"

std::vector<size_t> newest_wire_ranker::rank_wires(const std::vector<const bit_column*>&,
                                                   const std::vector<const bit_column*>& candidates,
                                                   const bit_column&, size_t count) const {
    std::vector<size_t> order;
    for (size_t index = candidates.size(); index > 0 && order.size() < count; --index)
        order.push_back(index - 1);
    return order;
}
