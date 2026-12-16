#ifndef RANDOM_CUT_MAKER_HPP
#define RANDOM_CUT_MAKER_HPP

#include <cstddef>
#include <optional>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "infrastructure/reach_store.hpp"
#include "debug_assert.hpp"

// Makes a random cut of the model or one of its helpers, without listing any, as likely as picking one from a list of
// every cut: its root is a node drawn with chance in proportion to the size of its subtree, up to a cap, since a node
// high in a tree roots many more cuts than one near the bottom, and a leaf roots only itself (it may still be swapped
// for another that agrees where it is seen, or grown). A node is drawn from the list of what the model reaches, every
// one as likely, and kept with chance its capped size over the cap, times its heat over the most, else another is
// drawn: no move walks the model, and places near recent changes, or tried less in vain, are likelier. The cut grows
// down from the root. At each node it takes in, it takes the node's whole subtree with one chance (in thousandths);
// otherwise it stops there with another, however many children the node has, severing them all; otherwise it takes
// each child with chance the mean over the node's child count (at most certain), so a node it goes on from takes the
// mean number of children whatever its width, goes on from each child taken, and severs the child, an input of the
// cut, if not. The cut stays small (subcritical) when a node takes fewer than one child on average: (1 - stop) * mean
// < 1. A child as deep below the root as the depth limit is always severed; a whole subtree knows no limit. Any
// connected region below any node can be made: a few nodes, a whole subtree, or a few nodes with whole subtrees hanging
// from them. Nothing when the model has no nodes.
template<typename IGetNodeCount, typename IGetNode, typename IGetHeat, typename IDraw>
struct random_cut_maker {
    random_cut_maker(IGetNodeCount& get_node_count, IGetNode& get_node, IGetHeat& get_heat, IDraw& draw,
                     size_t max_root_weight, size_t whole_subtree_permille, size_t stop_permille,
                     size_t child_mean_permille, size_t max_depth);
    std::optional<cut> make_cut(expression& model);
private:
    static size_t count_subtree(const expression& e, node_id id, size_t limit);
    void grow_cut(const expression& e, node_id id, size_t depth, std::vector<node_id>& frontier);

    IGetNodeCount& get_node_count_;
    IGetNode& get_node_;
    IGetHeat& get_heat_;
    IDraw& draw_;
    size_t max_root_weight_;
    size_t whole_subtree_permille_;
    size_t stop_permille_;
    size_t child_mean_permille_;
    size_t max_depth_;
};

#define RANDOM_CUT_MAKER_TEMPLATE \
    template<typename IGetNodeCount, typename IGetNode, typename IGetHeat, typename IDraw>
#define RANDOM_CUT_MAKER random_cut_maker<IGetNodeCount, IGetNode, IGetHeat, IDraw>

RANDOM_CUT_MAKER_TEMPLATE
RANDOM_CUT_MAKER::random_cut_maker(IGetNodeCount& get_node_count, IGetNode& get_node, IGetHeat& get_heat,
                                   IDraw& draw, size_t max_root_weight, size_t whole_subtree_permille,
                                   size_t stop_permille, size_t child_mean_permille, size_t max_depth)
    : get_node_count_(get_node_count)
    , get_node_(get_node)
    , get_heat_(get_heat)
    , draw_(draw)
    , max_root_weight_(max_root_weight)
    , whole_subtree_permille_(whole_subtree_permille)
    , stop_permille_(stop_permille)
    , child_mean_permille_(child_mean_permille)
    , max_depth_(max_depth) {}

RANDOM_CUT_MAKER_TEMPLATE
std::optional<cut> RANDOM_CUT_MAKER::make_cut(expression&) {
    DEBUG_ASSERT(max_root_weight_ > 0);
    DEBUG_ASSERT(stop_permille_ <= 1000);
    // Subcritical: a node the cut takes in takes fewer than one child on average.
    DEBUG_ASSERT((1000 - stop_permille_) * child_mean_permille_ < 1000 * 1000);
    const size_t node_count = get_node_count_.get_node_count();
    if (node_count == 0) return std::nullopt;
    while (true) {
        const auto [e, root] = get_node_.get_node(draw_.draw(node_count));
        const size_t weight = count_subtree(*e, root, max_root_weight_) * get_heat_.get_heat(root);
        if (draw_.draw(max_root_weight_ * k_core_max_heat) >= weight) continue;
        cut made{.expression = e, .root = root, .frontier = {}};
        grow_cut(*e, root, 0, made.frontier);
        return made;
    }
}

// The number of nodes in a node's subtree, counting no further than the limit. Recursive.
RANDOM_CUT_MAKER_TEMPLATE
size_t RANDOM_CUT_MAKER::count_subtree(const expression& e, node_id id, size_t limit) {
    size_t size = 1;
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    if (call == nullptr) return size;
    for (const node_id child : call->children) {
        if (size >= limit) break;
        size += count_subtree(e, child, limit - size);
    }
    return size;
}

// Takes in a node `depth` below the root: its whole subtree, or none of its children, or each child grown in turn or
// severed. Recursive.
RANDOM_CUT_MAKER_TEMPLATE
void RANDOM_CUT_MAKER::grow_cut(const expression& e, node_id id, size_t depth, std::vector<node_id>& frontier) {
    const bool whole_subtree = draw_.draw(1000) < whole_subtree_permille_;
    if (whole_subtree) return;
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    if (call == nullptr) return;
    const bool stopped = draw_.draw(1000) < stop_permille_;
    const size_t child_count = call->children.size();
    for (const node_id child : call->children) {
        const bool too_deep = depth + 1 >= max_depth_;
        const bool taken = !stopped && !too_deep && draw_.draw(1000 * child_count) < child_mean_permille_;
        if (taken) grow_cut(e, child, depth + 1, frontier);
        else frontier.push_back(child);
    }
}

#undef RANDOM_CUT_MAKER_TEMPLATE
#undef RANDOM_CUT_MAKER

#endif
