#ifndef WIRE_CHOOSER_HPP
#define WIRE_CHOOSER_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>
#include "value_objects/node_id.hpp"
#include "debug_assert.hpp"

// Chooses one of the sets of wires proposed for a cut, knowing nothing of who proposed them: the sets are grouped by
// how many wires they have, a group is drawn with weight e^(-(its count - the fewest) / temperature), so fewer wires
// are likelier, then a set of it uniformly. Draws nothing when there is one set.
template<typename IDraw>
struct wire_chooser {
    wire_chooser(IDraw& draw, double temperature);
    std::vector<node_id> choose_wires(const std::vector<std::vector<node_id>>& proposals);
private:
    static constexpr size_t k_resolution = 1000000000;

    IDraw& draw_;
    double temperature_;
};

#define WIRE_CHOOSER_TEMPLATE template<typename IDraw>
#define WIRE_CHOOSER wire_chooser<IDraw>

WIRE_CHOOSER_TEMPLATE
WIRE_CHOOSER::wire_chooser(IDraw& draw, double temperature)
    : draw_(draw)
    , temperature_(temperature) {}

WIRE_CHOOSER_TEMPLATE
std::vector<node_id> WIRE_CHOOSER::choose_wires(const std::vector<std::vector<node_id>>& proposals) {
    DEBUG_ASSERT(!proposals.empty());
    if (proposals.size() == 1) return proposals.front();
    std::vector<size_t> counts;
    std::vector<std::vector<size_t>> groups;
    for (size_t index = 0; index < proposals.size(); ++index) {
        const size_t count = proposals[index].size();
        const size_t group = std::find(counts.begin(), counts.end(), count) - counts.begin();
        if (group == counts.size()) {
            counts.push_back(count);
            groups.emplace_back();
        }
        groups[group].push_back(index);
    }
    const size_t fewest = *std::min_element(counts.begin(), counts.end());
    std::vector<double> weights;
    double total = 0;
    for (const size_t count : counts) {
        weights.push_back(std::exp(-static_cast<double>(count - fewest) / temperature_));
        total += weights.back();
    }
    double drawn = static_cast<double>(draw_.draw(k_resolution)) / static_cast<double>(k_resolution) * total;
    size_t chosen = groups.size() - 1;
    for (size_t index = 0; index < groups.size(); ++index) {
        if (drawn < weights[index]) {
            chosen = index;
            break;
        }
        drawn -= weights[index];
    }
    const std::vector<size_t>& options = groups[chosen];
    if (options.size() == 1) return proposals[options.front()];
    return proposals[options[draw_.draw(options.size())]];
}

#undef WIRE_CHOOSER_TEMPLATE
#undef WIRE_CHOOSER

#endif
