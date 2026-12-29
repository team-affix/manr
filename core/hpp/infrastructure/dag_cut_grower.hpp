#ifndef DAG_CUT_GROWER_HPP
#define DAG_CUT_GROWER_HPP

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
#include "value_objects/cut.hpp"
#include "value_objects/dag_cut.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "debug_assert.hpp"

// Grows a cut of shared syntax down from a root, taking every usage of the root, every step a choice: at each call it
// takes in, it takes everything below, or stops there, severing every child, or takes each child or severs it (an
// input of the cut), with the odds in thousandths that the caller gives: everything with one, stopping with another
// of the rest, and a child with the mean over the node's child count. A node reached by several paths is decided once,
// the first time it is met: taken in or severed, it is so for every path. A child as deep below the root as the depth
// limit is always severed. Every step is chosen by its odds: a leaf takes nothing, and stopping and growing are one
// way when no child is left to decide. A node taken in that other parents also use is shared, and stays for them when
// the cut is replaced.
template<typename IGetUsages, typename IChooseOdds>
struct dag_cut_grower {
    dag_cut_grower(IGetUsages& get_usages, IChooseOdds& choose_odds, size_t whole_subtree_permille,
                   size_t stop_permille, size_t child_mean_permille, size_t max_depth);
    dag_cut grow_cut(expression& e, node_id root);
private:
    using decided_t = std::unordered_set<node_id>;

    // The ways a call taken in may go, in the order they are offered.
    enum struct growth { whole, stop, grow };

    // Takes in a node `depth` below the root: everything below it, or none of its children, or each child not decided
    // yet grown in turn or severed. Recursive.
    void grow_node(const expression& e, node_id id, size_t depth, decided_t& decided, std::vector<node_id>& frontier);
    IGetUsages& get_usages_;
    IChooseOdds& choose_odds_;
    size_t whole_subtree_permille_;
    size_t stop_permille_;
    size_t child_mean_permille_;
    size_t max_depth_;
};

#define DAG_CUT_GROWER_TEMPLATE template<typename IGetUsages, typename IChooseOdds>
#define DAG_CUT_GROWER dag_cut_grower<IGetUsages, IChooseOdds>

DAG_CUT_GROWER_TEMPLATE
DAG_CUT_GROWER::dag_cut_grower(IGetUsages& get_usages, IChooseOdds& choose_odds, size_t whole_subtree_permille,
                               size_t stop_permille, size_t child_mean_permille, size_t max_depth)
    : get_usages_(get_usages)
    , choose_odds_(choose_odds)
    , whole_subtree_permille_(whole_subtree_permille)
    , stop_permille_(stop_permille)
    , child_mean_permille_(child_mean_permille)
    , max_depth_(max_depth) {}

DAG_CUT_GROWER_TEMPLATE
dag_cut DAG_CUT_GROWER::grow_cut(expression& e, node_id root) {
    DEBUG_ASSERT(whole_subtree_permille_ <= 1000);
    DEBUG_ASSERT(stop_permille_ <= 1000);
    // Subcritical: a node the cut takes in takes fewer than one child on average.
    DEBUG_ASSERT((1000 - stop_permille_) * child_mean_permille_ < 1000 * 1000);
    dag_cut made{.cut = cut{.expression = &e, .root = root, .frontier = {}}, .usages = {}};
    decided_t decided{root};
    grow_node(e, root, 0, decided, made.cut.frontier);
    const std::set<dag_usage>& usages = get_usages_.get_usages(root);
    DEBUG_ASSERT(!usages.empty());
    made.usages.assign(usages.begin(), usages.end());
    return made;
}

DAG_CUT_GROWER_TEMPLATE
void DAG_CUT_GROWER::grow_node(const expression& e, node_id id, size_t depth, decided_t& decided,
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
    const growth chosen = static_cast<growth>(choose_odds_.choose_odds(odds));
    if (chosen == growth::whole) return;
    const size_t child_count = call->children.size();
    const size_t taken_odds = std::min(child_mean_permille_, 1000 * child_count);
    for (const node_id child : call->children) {
        const bool first_met = decided.insert(child).second;
        if (!first_met) continue;
        const bool taken = chosen == growth::grow && !too_deep
                           && choose_odds_.choose_odds({taken_odds, 1000 * child_count - taken_odds}) == 0;
        if (taken) grow_node(e, child, depth + 1, decided, frontier);
        else frontier.push_back(child);
    }
}

#undef DAG_CUT_GROWER_TEMPLATE
#undef DAG_CUT_GROWER

#endif
