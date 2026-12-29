#ifndef DAG_UNIFORM_CUT_MAKER_HPP
#define DAG_UNIFORM_CUT_MAKER_HPP

#include <cstddef>
#include <optional>
#include <utility>
#include "value_objects/choice_options.hpp"
#include "value_objects/dag_cut.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Makes a cut of shared syntax rooted at any node the model reaches (its own or a helper's), every node as likely,
// grown from there: one draw among the listed nodes, so making a cut does not pass over the model. Nothing when no
// node is listed.
template<typename IGetNodeCount, typename IGetNode, typename IChoose, typename IGrowCut>
struct dag_uniform_cut_maker {
    dag_uniform_cut_maker(IGetNodeCount& get_node_count, IGetNode& get_node, IChoose& choose, IGrowCut& grow_cut);
    std::optional<dag_cut> make_cut(expression& model);
private:
    IGetNodeCount& get_node_count_;
    IGetNode& get_node_;
    IChoose& choose_;
    IGrowCut& grow_cut_;
};

#define DAG_UNIFORM_CUT_MAKER_TEMPLATE                                                                               \
    template<typename IGetNodeCount, typename IGetNode, typename IChoose, typename IGrowCut>
#define DAG_UNIFORM_CUT_MAKER dag_uniform_cut_maker<IGetNodeCount, IGetNode, IChoose, IGrowCut>

DAG_UNIFORM_CUT_MAKER_TEMPLATE
DAG_UNIFORM_CUT_MAKER::dag_uniform_cut_maker(IGetNodeCount& get_node_count, IGetNode& get_node, IChoose& choose,
                                             IGrowCut& grow_cut)
    : get_node_count_(get_node_count)
    , get_node_(get_node)
    , choose_(choose)
    , grow_cut_(grow_cut) {}

DAG_UNIFORM_CUT_MAKER_TEMPLATE
std::optional<dag_cut> DAG_UNIFORM_CUT_MAKER::make_cut(expression&) {
    const size_t node_count = get_node_count_.get_node_count();
    if (node_count == 0) return std::nullopt;
    const std::pair<expression*, node_id> root =
        get_node_.get_node(choose_.choose(choice_options{.count = node_count, .weights = {}}));
    return grow_cut_.grow_cut(*root.first, root.second);
}

#undef DAG_UNIFORM_CUT_MAKER_TEMPLATE
#undef DAG_UNIFORM_CUT_MAKER

#endif
