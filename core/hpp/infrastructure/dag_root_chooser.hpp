#ifndef DAG_ROOT_CHOOSER_HPP
#define DAG_ROOT_CHOOSER_HPP

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"
#include "debug_assert.hpp"

// Chooses the node a move is made at, among the nodes the model reaches (its own and its helpers'): each as likely as
// the number of distinct nodes below it, up to a cap, times its heat, so a node that roots a larger cut, or that was
// written near lately, is likelier. Nothing when the model has no nodes.
template<typename IGetNodeCount, typename IGetNode, typename IGetHeat, typename IWalkNodes, typename IChooseOdds>
struct dag_root_chooser {
    dag_root_chooser(IGetNodeCount& get_node_count, IGetNode& get_node, IGetHeat& get_heat, IWalkNodes& walk_nodes,
                     IChooseOdds& choose_odds, size_t max_root_weight);
    std::optional<std::pair<expression*, node_id>> choose_root();
private:
    IGetNodeCount& get_node_count_;
    IGetNode& get_node_;
    IGetHeat& get_heat_;
    IWalkNodes& walk_nodes_;
    IChooseOdds& choose_odds_;
    size_t max_root_weight_;
};

#define DAG_ROOT_CHOOSER_TEMPLATE                                                                                    \
    template<typename IGetNodeCount, typename IGetNode, typename IGetHeat, typename IWalkNodes,                      \
             typename IChooseOdds>
#define DAG_ROOT_CHOOSER dag_root_chooser<IGetNodeCount, IGetNode, IGetHeat, IWalkNodes, IChooseOdds>

DAG_ROOT_CHOOSER_TEMPLATE
DAG_ROOT_CHOOSER::dag_root_chooser(IGetNodeCount& get_node_count, IGetNode& get_node, IGetHeat& get_heat,
                                   IWalkNodes& walk_nodes, IChooseOdds& choose_odds, size_t max_root_weight)
    : get_node_count_(get_node_count)
    , get_node_(get_node)
    , get_heat_(get_heat)
    , walk_nodes_(walk_nodes)
    , choose_odds_(choose_odds)
    , max_root_weight_(max_root_weight) {}

DAG_ROOT_CHOOSER_TEMPLATE
std::optional<std::pair<expression*, node_id>> DAG_ROOT_CHOOSER::choose_root() {
    DEBUG_ASSERT(max_root_weight_ > 0);
    const size_t node_count = get_node_count_.get_node_count();
    if (node_count == 0) return std::nullopt;
    std::vector<size_t> odds(node_count);
    for (size_t index = 0; index < node_count; ++index) {
        const auto [e, id] = get_node_.get_node(index);
        const size_t below = walk_nodes_.walk_nodes(*e, id, {}, max_root_weight_).inside.size();
        odds[index] = std::min(max_root_weight_, below) * get_heat_.get_heat(id);
    }
    return get_node_.get_node(choose_odds_.choose_odds(odds));
}

#undef DAG_ROOT_CHOOSER_TEMPLATE
#undef DAG_ROOT_CHOOSER

#endif
