#ifndef RANDOM_WIRE_PROPOSER_HPP
#define RANDOM_WIRE_PROPOSER_HPP

#include <algorithm>
#include <cstddef>
#include <unordered_set>
#include <vector>
#include "value_objects/node_id.hpp"
#include "value_objects/wire_request.hpp"

// How many candidates the random wire proposer draws at most before it gives up.
inline constexpr size_t k_core_default_max_drawn_wires = 16;

// Proposes a set of wires drawn at random from the candidates, blind to the cut's current wires: candidates are drawn
// one at a time, each once, until they suffice, then trimmed. Proposes nothing if `max_drawn` of them do not suffice.
template<typename IDraw, typename ITestSufficiency, typename ITrimWires>
struct random_wire_proposer {
    random_wire_proposer(IDraw& draw, ITestSufficiency& test_sufficiency, ITrimWires& trim_wires,
                         size_t max_drawn = k_core_default_max_drawn_wires);
    std::vector<std::vector<node_id>> propose_wires(const wire_request& request);
private:
    IDraw& draw_;
    ITestSufficiency& test_sufficiency_;
    ITrimWires& trim_wires_;
    size_t max_drawn_;
};

#define RANDOM_WIRE_PROPOSER_TEMPLATE template<typename IDraw, typename ITestSufficiency, typename ITrimWires>
#define RANDOM_WIRE_PROPOSER random_wire_proposer<IDraw, ITestSufficiency, ITrimWires>

RANDOM_WIRE_PROPOSER_TEMPLATE
RANDOM_WIRE_PROPOSER::random_wire_proposer(IDraw& draw, ITestSufficiency& test_sufficiency, ITrimWires& trim_wires,
                                           size_t max_drawn)
    : draw_(draw)
    , test_sufficiency_(test_sufficiency)
    , trim_wires_(trim_wires)
    , max_drawn_(max_drawn) {}

RANDOM_WIRE_PROPOSER_TEMPLATE
std::vector<std::vector<node_id>> RANDOM_WIRE_PROPOSER::propose_wires(const wire_request& request) {
    const std::vector<node_id>& candidates = *request.candidates;
    const size_t most = std::min(max_drawn_, candidates.size());
    std::unordered_set<size_t> taken;
    std::vector<node_id> drawn;
    while (drawn.size() < most) {
        const size_t index = draw_.draw(candidates.size());
        if (!taken.insert(index).second) continue;
        drawn.push_back(candidates[index]);
        if (test_sufficiency_.test_sufficiency(request, drawn)) return {trim_wires_.trim_wires(request, drawn)};
    }
    return {};
}

#undef RANDOM_WIRE_PROPOSER_TEMPLATE
#undef RANDOM_WIRE_PROPOSER

#endif
