#ifndef DAG_RANDOM_CUT_MAKER_HPP
#define DAG_RANDOM_CUT_MAKER_HPP

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>
#include "infrastructure/reach_store.hpp"
#include "value_objects/choice_options.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/dag_cut.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "debug_assert.hpp"

// Makes a random cut of shared syntax as the tree's cut maker does, taking every usage of its root. Its
// root is a node chosen from the list of what the model reaches, every one as likely, and kept with chance the number
// of distinct nodes below it, up to a cap, over the cap, times its heat over the most, else another is chosen. The cut
// grows down from the root: at each node it takes in, it takes everything below with one chance (in thousandths);
// otherwise it stops there with another, severing every child; otherwise it takes each child with chance the mean
// over the node's child count, and severs it, an input of the cut, if not. A node reached by several paths is decided
// once, the first time it is met: taken in or severed, it is so for every path. A child as deep below the root as the
// depth limit is always severed. A node taken in that other parents also use is shared, and stays for them when the cut
// is replaced. Nothing when the model has no nodes. The root, and whether it is kept, are chosen; how the cut grows is
// drawn.
template<typename IGetNodeCount, typename IGetNode, typename IGetHeat, typename IGetUsages, typename IWalkNodes,
         typename IChoose, typename IDraw>
struct dag_random_cut_maker {
    dag_random_cut_maker(IGetNodeCount& get_node_count, IGetNode& get_node, IGetHeat& get_heat,
                         IGetUsages& get_usages, IWalkNodes& walk_nodes, IChoose& choose, IDraw& draw,
                         size_t max_root_weight, size_t whole_subtree_permille, size_t stop_permille,
                         size_t child_mean_permille, size_t max_depth);
    std::optional<dag_cut> make_cut(expression& model);
private:
    using decided_t = std::unordered_set<node_id>;

    void grow_cut(const expression& e, node_id id, size_t depth, decided_t& decided, std::vector<node_id>& frontier);
    IGetNodeCount& get_node_count_;
    IGetNode& get_node_;
    IGetHeat& get_heat_;
    IGetUsages& get_usages_;
    IWalkNodes& walk_nodes_;
    IChoose& choose_;
    IDraw& draw_;
    size_t max_root_weight_;
    size_t whole_subtree_permille_;
    size_t stop_permille_;
    size_t child_mean_permille_;
    size_t max_depth_;
};

#define DAG_RANDOM_CUT_MAKER_TEMPLATE                                                                                \
    template<typename IGetNodeCount, typename IGetNode, typename IGetHeat, typename IGetUsages,                      \
             typename IWalkNodes, typename IChoose, typename IDraw>
#define DAG_RANDOM_CUT_MAKER                                                                                         \
    dag_random_cut_maker<IGetNodeCount, IGetNode, IGetHeat, IGetUsages, IWalkNodes, IChoose, IDraw>

DAG_RANDOM_CUT_MAKER_TEMPLATE
DAG_RANDOM_CUT_MAKER::dag_random_cut_maker(IGetNodeCount& get_node_count, IGetNode& get_node, IGetHeat& get_heat,
                                           IGetUsages& get_usages, IWalkNodes& walk_nodes, IChoose& choose,
                                           IDraw& draw, size_t max_root_weight, size_t whole_subtree_permille,
                                           size_t stop_permille, size_t child_mean_permille, size_t max_depth)
    : get_node_count_(get_node_count)
    , get_node_(get_node)
    , get_heat_(get_heat)
    , get_usages_(get_usages)
    , walk_nodes_(walk_nodes)
    , choose_(choose)
    , draw_(draw)
    , max_root_weight_(max_root_weight)
    , whole_subtree_permille_(whole_subtree_permille)
    , stop_permille_(stop_permille)
    , child_mean_permille_(child_mean_permille)
    , max_depth_(max_depth) {}

DAG_RANDOM_CUT_MAKER_TEMPLATE
std::optional<dag_cut> DAG_RANDOM_CUT_MAKER::make_cut(expression&) {
    DEBUG_ASSERT(max_root_weight_ > 0);
    DEBUG_ASSERT(stop_permille_ <= 1000);
    // Subcritical: a node the cut takes in takes fewer than one child on average.
    DEBUG_ASSERT((1000 - stop_permille_) * child_mean_permille_ < 1000 * 1000);
    const size_t node_count = get_node_count_.get_node_count();
    if (node_count == 0) return std::nullopt;
    while (true) {
        const size_t chosen = choose_.choose(choice_options{.count = node_count, .weights = {}});
        const auto [e, root] = get_node_.get_node(chosen);
        const size_t below = walk_nodes_.walk_nodes(*e, root, {}, max_root_weight_).inside.size();
        const size_t weight = below * get_heat_.get_heat(root);
        const size_t most = max_root_weight_ * k_core_max_heat;
        const size_t kept = std::min(most, weight);
        if (choose_.choose(choice_options{.count = 2, .weights = {kept, most - kept}}) == 1) continue;
        dag_cut made{.cut = cut{.expression = e, .root = root, .frontier = {}}, .usages = {}};
        decided_t decided{root};
        grow_cut(*e, root, 0, decided, made.cut.frontier);
        const std::set<dag_usage>& usages = get_usages_.get_usages(root);
        DEBUG_ASSERT(!usages.empty());
        made.usages.assign(usages.begin(), usages.end());
        return made;
    }
}

// Takes in a node `depth` below the root: everything below it, or none of its children, or each child not decided
// yet grown in turn or severed. Recursive.
DAG_RANDOM_CUT_MAKER_TEMPLATE
void DAG_RANDOM_CUT_MAKER::grow_cut(const expression& e, node_id id, size_t depth, decided_t& decided,
                                    std::vector<node_id>& frontier) {
    const bool whole_subtree = draw_.draw(1000) < whole_subtree_permille_;
    if (whole_subtree) return;
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    if (call == nullptr) return;
    const bool stopped = draw_.draw(1000) < stop_permille_;
    const size_t child_count = call->children.size();
    for (const node_id child : call->children) {
        const bool first_met = decided.insert(child).second;
        if (!first_met) continue;
        const bool too_deep = depth + 1 >= max_depth_;
        const bool taken = !stopped && !too_deep && draw_.draw(1000 * child_count) < child_mean_permille_;
        if (taken) grow_cut(e, child, depth + 1, decided, frontier);
        else frontier.push_back(child);
    }
}

#undef DAG_RANDOM_CUT_MAKER_TEMPLATE
#undef DAG_RANDOM_CUT_MAKER

#endif
