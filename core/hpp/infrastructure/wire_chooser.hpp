#ifndef WIRE_CHOOSER_HPP
#define WIRE_CHOOSER_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>
#include "value_objects/choice_options.hpp"
#include "value_objects/node_id.hpp"
#include "debug_assert.hpp"

// Chooses one of the sets of wires proposed for a cut, knowing nothing of who proposed them: the sets are grouped by
// how many wires they have, each group as likely as e^(-(its count - the fewest) / temperature), so fewer wires are
// likelier, shared alike among its sets; the set is chosen, not drawn. No choice when there is one set.
template<typename IChoose>
struct wire_chooser {
    wire_chooser(IChoose& choose, double temperature);
    std::vector<node_id> choose_wires(const std::vector<std::vector<node_id>>& proposals);
private:
    // The weight of a group of the fewest wires.
    static constexpr size_t k_resolution = 1000000000;

    IChoose& choose_;
    double temperature_;
};

#define WIRE_CHOOSER_TEMPLATE template<typename IChoose>
#define WIRE_CHOOSER wire_chooser<IChoose>

WIRE_CHOOSER_TEMPLATE
WIRE_CHOOSER::wire_chooser(IChoose& choose, double temperature)
    : choose_(choose)
    , temperature_(temperature) {}

WIRE_CHOOSER_TEMPLATE
std::vector<node_id> WIRE_CHOOSER::choose_wires(const std::vector<std::vector<node_id>>& proposals) {
    DEBUG_ASSERT(!proposals.empty());
    if (proposals.size() == 1) return proposals.front();
    size_t fewest = proposals.front().size();
    for (const std::vector<node_id>& proposal : proposals)
        fewest = std::min(fewest, proposal.size());
    std::vector<size_t> weights;
    for (const std::vector<node_id>& proposal : proposals) {
        const size_t count = proposal.size();
        size_t sharing = 0;
        for (const std::vector<node_id>& other : proposals)
            sharing += other.size() == count ? 1 : 0;
        const double shared = static_cast<double>(sharing);
        const double weight = std::exp(-static_cast<double>(count - fewest) / temperature_) / shared;
        weights.push_back(std::max<size_t>(1, static_cast<size_t>(weight * static_cast<double>(k_resolution))));
    }
    return proposals[choose_.choose(choice_options{.count = proposals.size(), .weights = weights})];
}

#undef WIRE_CHOOSER_TEMPLATE
#undef WIRE_CHOOSER

#endif
