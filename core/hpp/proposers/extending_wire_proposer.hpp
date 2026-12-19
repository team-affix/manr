#ifndef EXTENDING_WIRE_PROPOSER_HPP
#define EXTENDING_WIRE_PROPOSER_HPP

#include <cstddef>
#include <unordered_set>
#include <vector>
#include "value_objects/node_id.hpp"
#include "value_objects/wire_request.hpp"

// How many candidates the extending wire proposer adds to the cut's current wires.
inline constexpr size_t k_core_default_added_wires = 4;

// Proposes the cut's current wires, which suffice, with up to `added` candidates drawn at random beside them, then
// trimmed: so a current wire a new one makes needless is left out, and the set may swap wires for others.
template<typename IDraw, typename ITrimWires>
struct extending_wire_proposer {
    extending_wire_proposer(IDraw& draw, ITrimWires& trim_wires, size_t added = k_core_default_added_wires);
    std::vector<std::vector<node_id>> propose_wires(const wire_request& request);
private:
    IDraw& draw_;
    ITrimWires& trim_wires_;
    size_t added_;
};

#define EXTENDING_WIRE_PROPOSER_TEMPLATE template<typename IDraw, typename ITrimWires>
#define EXTENDING_WIRE_PROPOSER extending_wire_proposer<IDraw, ITrimWires>

EXTENDING_WIRE_PROPOSER_TEMPLATE
EXTENDING_WIRE_PROPOSER::extending_wire_proposer(IDraw& draw, ITrimWires& trim_wires, size_t added)
    : draw_(draw)
    , trim_wires_(trim_wires)
    , added_(added) {}

EXTENDING_WIRE_PROPOSER_TEMPLATE
std::vector<std::vector<node_id>> EXTENDING_WIRE_PROPOSER::propose_wires(const wire_request& request) {
    const std::vector<node_id>& candidates = *request.candidates;
    std::vector<node_id> wires = *request.current;
    std::unordered_set<node_id> taken(wires.begin(), wires.end());
    // A draw may meet a wire already taken; a few draws per wire added are enough.
    for (size_t tried = 0; tried < 4 * added_ && !candidates.empty(); ++tried) {
        const node_id drawn = candidates[draw_.draw(candidates.size())];
        if (!taken.insert(drawn).second) continue;
        wires.push_back(drawn);
        if (taken.size() == request.current->size() + added_) break;
    }
    return {trim_wires_.trim_wires(request, wires)};
}

#undef EXTENDING_WIRE_PROPOSER_TEMPLATE
#undef EXTENDING_WIRE_PROPOSER

#endif
