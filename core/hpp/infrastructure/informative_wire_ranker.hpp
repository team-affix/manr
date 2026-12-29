#ifndef INFORMATIVE_WIRE_RANKER_HPP
#define INFORMATIVE_WIRE_RANKER_HPP

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/bit_column.hpp"

// Ranks candidate wires by how much each tells of an output beyond what some given wires already tell, as they are
// weighed; one that tells nothing weighs nothing. Gives the indices of the best, as many as asked for, best first;
// ties keep the candidates' order.
template<typename IWeighWires>
struct informative_wire_ranker {
    informative_wire_ranker(IWeighWires& weigh_wires);
    std::vector<size_t> rank_wires(const std::vector<const bit_column*>& given,
                                   const std::vector<const bit_column*>& candidates, const bit_column& output,
                                   size_t count) const;
private:
    IWeighWires& weigh_wires_;
};

#define INFORMATIVE_WIRE_RANKER_TEMPLATE template<typename IWeighWires>
#define INFORMATIVE_WIRE_RANKER informative_wire_ranker<IWeighWires>

INFORMATIVE_WIRE_RANKER_TEMPLATE
INFORMATIVE_WIRE_RANKER::informative_wire_ranker(IWeighWires& weigh_wires)
    : weigh_wires_(weigh_wires) {}

INFORMATIVE_WIRE_RANKER_TEMPLATE
std::vector<size_t> INFORMATIVE_WIRE_RANKER::rank_wires(const std::vector<const bit_column*>& given,
                                                        const std::vector<const bit_column*>& candidates,
                                                        const bit_column& output, size_t count) const {
    const std::vector<std::optional<double>> weights = weigh_wires_.weigh_wires(given, candidates, output);
    // Best first: the weight negated, then the index, so ties keep the candidates' order.
    std::vector<std::pair<double, size_t>> ranked;
    for (size_t index = 0; index < candidates.size(); ++index)
        ranked.emplace_back(-weights[index].value_or(0.0), index);
    std::sort(ranked.begin(), ranked.end());
    std::vector<size_t> order;
    for (size_t index = 0; index < std::min(count, ranked.size()); ++index)
        order.push_back(ranked[index].second);
    return order;
}

#undef INFORMATIVE_WIRE_RANKER_TEMPLATE
#undef INFORMATIVE_WIRE_RANKER

#endif
