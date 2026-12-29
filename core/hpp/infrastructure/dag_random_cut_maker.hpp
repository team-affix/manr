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

// Makes a cut of shared syntax as the tree's cut maker does, taking every usage of its root, every step a choice. Its
// root is one of the nodes the model reaches, each as likely as the number of distinct nodes below it, up to a cap,
// times its heat. The cut grows down from the root: at each call it takes in, it takes everything below, or stops
// there, severing every child, or takes each child or severs it (an input of the cut), with the odds in thousandths
// that the caller gives: everything with one, stopping with another of the rest, and a child with the mean over the
// node's child count. A node reached by several paths is decided once, the first time it is met: taken in or severed,
// it is so for every path. A child as deep below the root as the depth limit is always severed. Only steps with more
// than one way to go are choices: a leaf takes nothing, stopping and growing are one when no child is left to decide,
// and an option of no odds is none. A node taken in that other parents also use is shared, and stays for them when the
// cut is replaced. Nothing when the model has no nodes.
template<typename IGetNodeCount, typename IGetNode, typename IGetHeat, typename IGetUsages, typename IWalkNodes,
         typename IChoose>
struct dag_random_cut_maker {
    dag_random_cut_maker(IGetNodeCount& get_node_count, IGetNode& get_node, IGetHeat& get_heat,
                         IGetUsages& get_usages, IWalkNodes& walk_nodes, IChoose& choose, size_t max_root_weight, size_t whole_subtree_permille, size_t stop_permille,
                         size_t child_mean_permille, size_t max_depth);
    std::optional<dag_cut> make_cut(expression& model);
private:
    using decided_t = std::unordered_set<node_id>;

    // The ways a call taken in may go, in the order they are offered.
    enum struct growth { whole, stop, grow };

    void grow_cut(const expression& e, node_id id, size_t depth, decided_t& decided, std::vector<node_id>& frontier);
    // Chooses among the options of positive odds: the one there is, without a choice.
    size_t choose_option(const std::vector<size_t>& odds);
    IGetNodeCount& get_node_count_;
    IGetNode& get_node_;
    IGetHeat& get_heat_;
    IGetUsages& get_usages_;
    IWalkNodes& walk_nodes_;
    IChoose& choose_;
    size_t max_root_weight_;
    size_t whole_subtree_permille_;
    size_t stop_permille_;
    size_t child_mean_permille_;
    size_t max_depth_;
};

#define DAG_RANDOM_CUT_MAKER_TEMPLATE                                                                                \
    template<typename IGetNodeCount, typename IGetNode, typename IGetHeat, typename IGetUsages,                      \
             typename IWalkNodes, typename IChoose>
#define DAG_RANDOM_CUT_MAKER                                                                                         \
    dag_random_cut_maker<IGetNodeCount, IGetNode, IGetHeat, IGetUsages, IWalkNodes, IChoose>

DAG_RANDOM_CUT_MAKER_TEMPLATE
DAG_RANDOM_CUT_MAKER::dag_random_cut_maker(IGetNodeCount& get_node_count, IGetNode& get_node, IGetHeat& get_heat,
                                           IGetUsages& get_usages, IWalkNodes& walk_nodes, IChoose& choose,
                                           size_t max_root_weight, size_t whole_subtree_permille,
                                           size_t stop_permille, size_t child_mean_permille, size_t max_depth)
    : get_node_count_(get_node_count)
    , get_node_(get_node)
    , get_heat_(get_heat)
    , get_usages_(get_usages)
    , walk_nodes_(walk_nodes)
    , choose_(choose)
    , max_root_weight_(max_root_weight)
    , whole_subtree_permille_(whole_subtree_permille)
    , stop_permille_(stop_permille)
    , child_mean_permille_(child_mean_permille)
    , max_depth_(max_depth) {}

DAG_RANDOM_CUT_MAKER_TEMPLATE
std::optional<dag_cut> DAG_RANDOM_CUT_MAKER::make_cut(expression&) {
    DEBUG_ASSERT(max_root_weight_ > 0);
    DEBUG_ASSERT(whole_subtree_permille_ <= 1000);
    DEBUG_ASSERT(stop_permille_ <= 1000);
    // Subcritical: a node the cut takes in takes fewer than one child on average.
    DEBUG_ASSERT((1000 - stop_permille_) * child_mean_permille_ < 1000 * 1000);
    const size_t node_count = get_node_count_.get_node_count();
    if (node_count == 0) return std::nullopt;
    std::vector<size_t> weights(node_count);
    for (size_t index = 0; index < node_count; ++index) {
        const auto [e, id] = get_node_.get_node(index);
        const size_t below = walk_nodes_.walk_nodes(*e, id, {}, max_root_weight_).inside.size();
        weights[index] = std::min(max_root_weight_, below) * get_heat_.get_heat(id);
    }
    const size_t chosen = choose_option(weights);
    const auto [e, root] = get_node_.get_node(chosen);
    dag_cut made{.cut = cut{.expression = e, .root = root, .frontier = {}}, .usages = {}};
    decided_t decided{root};
    grow_cut(*e, root, 0, decided, made.cut.frontier);
    const std::set<dag_usage>& usages = get_usages_.get_usages(root);
    DEBUG_ASSERT(!usages.empty());
    made.usages.assign(usages.begin(), usages.end());
    return made;
}

// Takes in a node `depth` below the root: everything below it, or none of its children, or each child not decided
// yet grown in turn or severed. Recursive.
DAG_RANDOM_CUT_MAKER_TEMPLATE
void DAG_RANDOM_CUT_MAKER::grow_cut(const expression& e, node_id id, size_t depth, decided_t& decided,
                                    std::vector<node_id>& frontier) {
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    if (call == nullptr) return;
    const bool too_deep = depth + 1 >= max_depth_;
    bool open = false;
    for (const node_id child : call->children)
        open = open || (!too_deep && !decided.contains(child));
    const size_t rest = 1000 - whole_subtree_permille_;
    std::vector<size_t> odds{whole_subtree_permille_ * 1000, rest * stop_permille_, rest * (1000 - stop_permille_)};
    if (!open) {
        odds[1] += odds[2];
        odds[2] = 0;
    }
    const growth chosen = static_cast<growth>(choose_option(odds));
    if (chosen == growth::whole) return;
    const size_t child_count = call->children.size();
    const size_t taken_odds = std::min(child_mean_permille_, 1000 * child_count);
    for (const node_id child : call->children) {
        const bool first_met = decided.insert(child).second;
        if (!first_met) continue;
        const bool taken = chosen == growth::grow && !too_deep
                           && choose_option({taken_odds, 1000 * child_count - taken_odds}) == 0;
        if (taken) grow_cut(e, child, depth + 1, decided, frontier);
        else frontier.push_back(child);
    }
}

DAG_RANDOM_CUT_MAKER_TEMPLATE
size_t DAG_RANDOM_CUT_MAKER::choose_option(const std::vector<size_t>& odds) {
    std::vector<size_t> options;
    std::vector<size_t> weights;
    for (size_t index = 0; index < odds.size(); ++index) {
        if (odds[index] == 0) continue;
        options.push_back(index);
        weights.push_back(odds[index]);
    }
    DEBUG_ASSERT(!options.empty());
    if (options.size() == 1) return options.front();
    return options[choose_.choose(choice_options{.count = options.size(), .weights = weights})];
}

#undef DAG_RANDOM_CUT_MAKER_TEMPLATE
#undef DAG_RANDOM_CUT_MAKER

#endif
