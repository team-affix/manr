#ifndef DAG_RANDOM_CUT_MAKER_HPP
#define DAG_RANDOM_CUT_MAKER_HPP

#include <optional>
#include <utility>
#include "value_objects/dag_cut.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Makes a cut of shared syntax as the tree's cut maker does: its root is chosen, then it is grown from there. Nothing
// when no root can be chosen.
template<typename IChooseRoot, typename IGrowCut>
struct dag_random_cut_maker {
    dag_random_cut_maker(IChooseRoot& choose_root, IGrowCut& grow_cut);
    std::optional<dag_cut> make_cut(expression& model);
private:
    IChooseRoot& choose_root_;
    IGrowCut& grow_cut_;
};

#define DAG_RANDOM_CUT_MAKER_TEMPLATE template<typename IChooseRoot, typename IGrowCut>
#define DAG_RANDOM_CUT_MAKER dag_random_cut_maker<IChooseRoot, IGrowCut>

DAG_RANDOM_CUT_MAKER_TEMPLATE
DAG_RANDOM_CUT_MAKER::dag_random_cut_maker(IChooseRoot& choose_root, IGrowCut& grow_cut)
    : choose_root_(choose_root)
    , grow_cut_(grow_cut) {}

DAG_RANDOM_CUT_MAKER_TEMPLATE
std::optional<dag_cut> DAG_RANDOM_CUT_MAKER::make_cut(expression&) {
    const std::optional<std::pair<expression*, node_id>> root = choose_root_.choose_root();
    if (!root.has_value()) return std::nullopt;
    return grow_cut_.grow_cut(*root.value().first, root.value().second);
}

#undef DAG_RANDOM_CUT_MAKER_TEMPLATE
#undef DAG_RANDOM_CUT_MAKER

#endif
