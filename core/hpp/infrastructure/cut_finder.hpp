#ifndef CUT_FINDER_HPP
#define CUT_FINDER_HPP

#include <cstddef>
#include <variant>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// How many nodes a small cut may hold, and how many small cuts one root may have, unless the caller says otherwise.
inline constexpr size_t k_core_default_max_cut_size = 4;
inline constexpr size_t k_core_default_max_cuts_per_root = 16;

// Finds the cuts worth trying in a model and every expression it reaches. Each call node with children roots two
// kinds: its whole subtree, which a synthesizer may rebuild from the expression's arguments, and small cuts that keep
// some of the subtree outside, up to the given limits. A leaf roots none: nothing is smaller than one node.
template<typename IFindExpressions>
struct cut_finder {
    cut_finder(IFindExpressions& find_expressions);
    std::vector<cut> find_cuts(expression& model, size_t max_cut_size = k_core_default_max_cut_size,
                               size_t max_cuts_per_root = k_core_default_max_cuts_per_root) const;
private:
    void grow_cut(expression& e, node_id root, size_t interior_size, std::vector<node_id> pending,
                  std::vector<node_id> frontier, size_t max_cut_size, size_t max_cuts, std::vector<cut>& cuts) const;

    IFindExpressions& find_expressions_;
};

#define CUT_FINDER_TEMPLATE template<typename IFindExpressions>
#define CUT_FINDER cut_finder<IFindExpressions>

CUT_FINDER_TEMPLATE
CUT_FINDER::cut_finder(IFindExpressions& find_expressions)
    : find_expressions_(find_expressions) {}

CUT_FINDER_TEMPLATE
std::vector<cut> CUT_FINDER::find_cuts(expression& model, size_t max_cut_size, size_t max_cuts_per_root) const {
    std::vector<cut> cuts;
    for (expression* const e : find_expressions_.find_expressions(model, {})) {
        for (const auto& [id, rooted] : e->nodes) {
            const node::call* call = std::get_if<node::call>(&rooted.content);
            if (call == nullptr || call->children.empty()) continue;
            cuts.push_back(cut{.expression = e, .root = id, .frontier = {}});
            const size_t limit = cuts.size() + max_cuts_per_root;
            grow_cut(*e, id, 1, call->children, {}, max_cut_size, limit, cuts);
        }
    }
    return cuts;
}

// Takes the next pending node either as a frontier node or, while there is room, into the cut. Only cuts with a
// frontier are kept here; the whole subtree is found once, above.
CUT_FINDER_TEMPLATE
void CUT_FINDER::grow_cut(expression& e, node_id root, size_t interior_size, std::vector<node_id> pending,
                          std::vector<node_id> frontier, size_t max_cut_size, size_t max_cuts,
                          std::vector<cut>& cuts) const {
    if (cuts.size() >= max_cuts) return;
    if (pending.empty()) {
        if (!frontier.empty()) cuts.push_back(cut{.expression = &e, .root = root, .frontier = std::move(frontier)});
        return;
    }
    const node_id next = pending.back();
    pending.pop_back();
    std::vector<node_id> cut_below = frontier;
    cut_below.push_back(next);
    grow_cut(e, root, interior_size, pending, std::move(cut_below), max_cut_size, max_cuts, cuts);
    if (interior_size >= max_cut_size) return;
    const node::call* call = std::get_if<node::call>(&e.nodes.at(next).content);
    if (call != nullptr) pending.insert(pending.end(), call->children.begin(), call->children.end());
    grow_cut(e, root, interior_size + 1, std::move(pending), std::move(frontier), max_cut_size, max_cuts, cuts);
}

#undef CUT_FINDER_TEMPLATE
#undef CUT_FINDER

#endif
