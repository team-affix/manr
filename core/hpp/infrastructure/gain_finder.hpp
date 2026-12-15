#ifndef GAIN_FINDER_HPP
#define GAIN_FINDER_HPP

#include <cstddef>
#include <optional>
#include <unordered_map>
#include <variant>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/traced_cut.hpp"

// Finds how many nodes the model loses if a candidate replaces a cut and the call is then inlined. Going: the cut's
// interior, the edges the candidate never reads, and every expression only those reached. Coming: the candidate's
// nodes (a read of an edge is the edge itself, a read of an argument a param node) and every expression the
// candidate reaches that the model did not. Returns nothing when the call could not be inlined: an edge that is not a
// param, read twice, would be computed twice. Which expressions come and go is told by how many calls reach each, as
// kept where what the model reaches is listed: the calls the candidate brings are added first, then the calls going
// taken away, and an expression left with none goes with its own calls. Only what comes and goes is visited.
template<typename IGetCallers>
struct gain_finder {
    gain_finder(IGetCallers& get_callers);
    std::optional<long long> find_gain(const traced_cut& traced, const function_definition& candidate,
                                       expression& model) const;
private:
    using calls_t = std::unordered_map<const expression*, long long>;

    void collect_subtree(const expression& e, node_id id, std::vector<node_id>& collected) const;
    long long bring_calls(const expression& e, calls_t& calls) const;
    long long take_call(const node& taken, calls_t& calls) const;

    IGetCallers& get_callers_;
};

#define GAIN_FINDER_TEMPLATE template<typename IGetCallers>
#define GAIN_FINDER gain_finder<IGetCallers>

GAIN_FINDER_TEMPLATE
GAIN_FINDER::gain_finder(IGetCallers& get_callers)
    : get_callers_(get_callers) {}

GAIN_FINDER_TEMPLATE
std::optional<long long> GAIN_FINDER::find_gain(const traced_cut& traced, const function_definition& candidate,
                                                expression&) const {
    if (candidate.expression == nullptr) return std::nullopt;
    const expression& cut_expression = *traced.cut.expression;
    const std::vector<node_id>& edges = traced.region.edges;
    std::vector<size_t> reads(candidate.expression->parameter_count, 0);
    long long added = 0;
    for (const auto& [id, inner] : candidate.expression->nodes) {
        const node::param* param = std::get_if<node::param>(&inner.content);
        if (param == nullptr) ++added;
        else ++reads[param->index];
    }
    std::vector<node_id> removed = traced.region.interior;
    for (size_t index = 0; index < reads.size(); ++index) {
        const bool edge = index < edges.size();
        if (!edge) {
            added += static_cast<long long>(reads[index]);
            continue;
        }
        if (reads[index] == 0) {
            collect_subtree(cut_expression, edges[index], removed);
            continue;
        }
        if (reads[index] == 1) continue;
        const bool edge_is_param = std::holds_alternative<node::param>(cut_expression.nodes.at(edges[index]).content);
        if (!edge_is_param) return std::nullopt;
        added += static_cast<long long>(reads[index] - 1);
    }
    calls_t calls;
    long long gain = static_cast<long long>(removed.size()) - added - bring_calls(*candidate.expression, calls);
    for (const node_id going : removed)
        gain += take_call(cut_expression.nodes.at(going), calls);
    return gain;
}

GAIN_FINDER_TEMPLATE
void GAIN_FINDER::collect_subtree(const expression& e, node_id id, std::vector<node_id>& collected) const {
    collected.push_back(id);
    const node::call* call = std::get_if<node::call>(&e.nodes.at(id).content);
    if (call == nullptr) return;
    for (const node_id child : call->children)
        collect_subtree(e, child, collected);
}

// Adds the calls an expression makes to how many calls reach each callee, and does the same for a callee no call
// reached before. Returns the nodes of the expressions brought so. Recursive.
GAIN_FINDER_TEMPLATE
long long GAIN_FINDER::bring_calls(const expression& e, calls_t& calls) const {
    long long brought = 0;
    for (const auto& [id, found] : e.nodes) {
        const node::call* const call = std::get_if<node::call>(&found.content);
        if (call == nullptr || call->definition->expression == nullptr) continue;
        const expression* const callee = call->definition->expression.get();
        const auto [counted, first] = calls.emplace(callee, static_cast<long long>(get_callers_.get_callers(callee)));
        ++counted->second;
        const bool reached_before = counted->second > 1;
        if (!first || reached_before) continue;
        brought += static_cast<long long>(callee->nodes.size()) + bring_calls(*callee, calls);
    }
    return brought;
}

// Takes away the call a node going makes, if any, and with an expression left with no call, its nodes and calls.
// Returns the nodes of the expressions gone so. Recursive.
GAIN_FINDER_TEMPLATE
long long GAIN_FINDER::take_call(const node& taken, calls_t& calls) const {
    const node::call* const call = std::get_if<node::call>(&taken.content);
    if (call == nullptr || call->definition->expression == nullptr) return 0;
    const expression* const callee = call->definition->expression.get();
    const auto counted = calls.emplace(callee, static_cast<long long>(get_callers_.get_callers(callee))).first;
    --counted->second;
    if (counted->second != 0) return 0;
    long long gone = static_cast<long long>(callee->nodes.size());
    for (const auto& [id, found] : callee->nodes)
        gone += take_call(found, calls);
    return gone;
}

#undef GAIN_FINDER_TEMPLATE
#undef GAIN_FINDER

#endif
