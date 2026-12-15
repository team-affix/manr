#ifndef RANDOM_CUT_MAKER_HPP
#define RANDOM_CUT_MAKER_HPP

#include <algorithm>
#include <cstddef>
#include <optional>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Makes a random cut of the model or one of its helpers, without listing any, as likely as picking one from a list of
// every cut: its root is a node drawn with chance in proportion to the size of its subtree, up to a cap, since a node
// high in a tree roots many more cuts than one near the bottom, and a leaf roots only itself (it may still be swapped
// for another that agrees where it is seen, or grown). The cut grows down from the root. At each node it takes in, it
// takes the node's whole subtree with one chance (in thousandths); otherwise it takes each child with another chance
// and goes on from there, and severs the child, an input of the cut, if not. A child as deep below the root as the
// depth limit is always severed; a whole subtree knows no limit. Any connected region below any node can be made: a
// few nodes, a whole subtree, or a few nodes with whole subtrees hanging from them. Nothing when the model has no
// nodes.
template<typename IFindExpressions, typename IDraw>
struct random_cut_maker {
    random_cut_maker(IFindExpressions& find_expressions, IDraw& draw, size_t max_root_weight,
                     size_t whole_subtree_permille, size_t child_permille, size_t max_depth);
    std::optional<cut> make_cut(expression& model);
private:
    static size_t count_subtree(const expression& e, node_id id, std::unordered_map<node_id, size_t>& counted);
    void grow_cut(const expression& e, node_id id, size_t depth, std::vector<node_id>& frontier);

    IFindExpressions& find_expressions_;
    IDraw& draw_;
    size_t max_root_weight_;
    size_t whole_subtree_permille_;
    size_t child_permille_;
    size_t max_depth_;
};

#define RANDOM_CUT_MAKER_TEMPLATE template<typename IFindExpressions, typename IDraw>
#define RANDOM_CUT_MAKER random_cut_maker<IFindExpressions, IDraw>

RANDOM_CUT_MAKER_TEMPLATE
RANDOM_CUT_MAKER::random_cut_maker(IFindExpressions& find_expressions, IDraw& draw, size_t max_root_weight,
                                   size_t whole_subtree_permille, size_t child_permille, size_t max_depth)
    : find_expressions_(find_expressions)
    , draw_(draw)
    , max_root_weight_(max_root_weight)
    , whole_subtree_permille_(whole_subtree_permille)
    , child_permille_(child_permille)
    , max_depth_(max_depth) {}

RANDOM_CUT_MAKER_TEMPLATE
std::optional<cut> RANDOM_CUT_MAKER::make_cut(expression& model) {
    std::vector<std::pair<expression*, node_id>> nodes;
    std::vector<size_t> weight_ends;
    size_t total_weight = 0;
    for (expression* const searched : find_expressions_.find_expressions(model, {})) {
        std::unordered_map<node_id, size_t> counted;
        for (const auto& [id, found] : searched->nodes) {
            total_weight += std::min(count_subtree(*searched, id, counted), max_root_weight_);
            nodes.emplace_back(searched, id);
            weight_ends.push_back(total_weight);
        }
    }
    if (nodes.empty()) return std::nullopt;
    const size_t drawn = draw_.draw(total_weight);
    const size_t index = std::upper_bound(weight_ends.begin(), weight_ends.end(), drawn) - weight_ends.begin();
    const std::pair<expression*, node_id> root = nodes[index];
    cut made{.expression = root.first, .root = root.second, .frontier = {}};
    grow_cut(*root.first, root.second, 0, made.frontier);
    return made;
}

// The number of nodes in a node's subtree, each counted once in `counted`. Recursive.
RANDOM_CUT_MAKER_TEMPLATE
size_t RANDOM_CUT_MAKER::count_subtree(const expression& e, node_id id, std::unordered_map<node_id, size_t>& counted) {
    const auto found = counted.find(id);
    if (found != counted.end()) return found->second;
    size_t size = 1;
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    if (call != nullptr)
        for (const node_id child : call->children)
            size += count_subtree(e, child, counted);
    counted.emplace(id, size);
    return size;
}

// Takes in a node `depth` below the root: its whole subtree, or each child grown in turn or severed. Recursive.
RANDOM_CUT_MAKER_TEMPLATE
void RANDOM_CUT_MAKER::grow_cut(const expression& e, node_id id, size_t depth, std::vector<node_id>& frontier) {
    const bool whole_subtree = draw_.draw(1000) < whole_subtree_permille_;
    if (whole_subtree) return;
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    if (call == nullptr) return;
    for (const node_id child : call->children) {
        const bool too_deep = depth + 1 >= max_depth_;
        const bool taken = !too_deep && draw_.draw(1000) < child_permille_;
        if (taken) grow_cut(e, child, depth + 1, frontier);
        else frontier.push_back(child);
    }
}

#undef RANDOM_CUT_MAKER_TEMPLATE
#undef RANDOM_CUT_MAKER

#endif
