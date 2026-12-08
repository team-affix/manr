#ifndef GAIN_FINDER_HPP
#define GAIN_FINDER_HPP

#include <cstddef>
#include <optional>
#include <unordered_set>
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
// param, read twice, would be computed twice.
template<typename IFindExpressions>
struct gain_finder {
    gain_finder(IFindExpressions& find_expressions);
    std::optional<long long> find_gain(const traced_cut& traced, const function_definition& candidate,
                                       expression& model) const;
private:
    void collect_subtree(const expression& e, node_id id, std::vector<node_id>& collected) const;

    IFindExpressions& find_expressions_;
};

#define GAIN_FINDER_TEMPLATE template<typename IFindExpressions>
#define GAIN_FINDER gain_finder<IFindExpressions>

GAIN_FINDER_TEMPLATE
GAIN_FINDER::gain_finder(IFindExpressions& find_expressions)
    : find_expressions_(find_expressions) {}

GAIN_FINDER_TEMPLATE
std::optional<long long> GAIN_FINDER::find_gain(const traced_cut& traced, const function_definition& candidate,
                                                expression& model) const {
    if (candidate.expression == nullptr) return std::nullopt;
    const expression& cut_expression = *traced.cut.expression;
    const std::vector<node_id>& edges = traced.region.edges;
    std::vector<size_t> reads(candidate.expression->parameter_types.size(), 0);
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
    const std::vector<expression*> before = find_expressions_.find_expressions(model, {});
    const std::vector<expression*> kept = find_expressions_.find_expressions(model, removed);
    const std::vector<expression*> brought = find_expressions_.find_expressions(*candidate.expression, {});
    const std::unordered_set<const expression*> before_set(before.begin(), before.end());
    std::unordered_set<const expression*> after_set(kept.begin(), kept.end());
    after_set.insert(brought.begin() + 1, brought.end());
    long long gain = static_cast<long long>(removed.size()) - added;
    for (const expression* const reached : before)
        if (!after_set.contains(reached)) gain += static_cast<long long>(reached->nodes.size());
    for (auto reached = brought.begin() + 1; reached != brought.end(); ++reached)
        if (!before_set.contains(*reached)) gain -= static_cast<long long>((*reached)->nodes.size());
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

#undef GAIN_FINDER_TEMPLATE
#undef GAIN_FINDER

#endif
