#ifndef PLACED_MOVE_LISTER_HPP
#define PLACED_MOVE_LISTER_HPP

#include <utility>
#include <vector>
#include "value_objects/dag_rewrites.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/placed_moves.hpp"

// Lists what can be made at a place of shared syntax: the rewrites of the laws that can be written there, whether it
// calls a helper, its merges into partners computing the same bits in every evaluation of its expression, with those
// evaluations, and whether the model has a helper.
template<typename IListRewrites, typename IFindHelperCall, typename IListEvaluations, typename IPickEvaluations,
         typename IListMerges, typename IGetHelpers>
struct placed_move_lister {
    placed_move_lister(IListRewrites& list_rewrites, IFindHelperCall& find_helper_call,
                       IListEvaluations& list_evaluations, IPickEvaluations& pick_evaluations,
                       IListMerges& list_merges, IGetHelpers& get_helpers);
    placed_moves list_moves(expression& e, node_id id);
private:
    IListRewrites& list_rewrites_;
    IFindHelperCall& find_helper_call_;
    IListEvaluations& list_evaluations_;
    IPickEvaluations& pick_evaluations_;
    IListMerges& list_merges_;
    IGetHelpers& get_helpers_;
};

#define PLACED_MOVE_LISTER_TEMPLATE                                                                                  \
    template<typename IListRewrites, typename IFindHelperCall, typename IListEvaluations,                           \
             typename IPickEvaluations, typename IListMerges, typename IGetHelpers>
#define PLACED_MOVE_LISTER                                                                                           \
    placed_move_lister<IListRewrites, IFindHelperCall, IListEvaluations, IPickEvaluations, IListMerges, IGetHelpers>

PLACED_MOVE_LISTER_TEMPLATE
PLACED_MOVE_LISTER::placed_move_lister(IListRewrites& list_rewrites, IFindHelperCall& find_helper_call,
                                       IListEvaluations& list_evaluations, IPickEvaluations& pick_evaluations,
                                       IListMerges& list_merges, IGetHelpers& get_helpers)
    : list_rewrites_(list_rewrites)
    , find_helper_call_(find_helper_call)
    , list_evaluations_(list_evaluations)
    , pick_evaluations_(pick_evaluations)
    , list_merges_(list_merges)
    , get_helpers_(get_helpers) {}

PLACED_MOVE_LISTER_TEMPLATE
placed_moves PLACED_MOVE_LISTER::list_moves(expression& e, node_id id) {
    dag_rewrites rewrites = list_rewrites_.list_rewrites(e, id);
    const bool inlinable = find_helper_call_.find_helper_call(e, id) != nullptr;
    std::vector<std::pair<evaluation*, record*>> evaluations = list_evaluations_.list_evaluations(&e);
    std::vector<dag_merge> merges = list_merges_.list_merges(e, id, pick_evaluations_.pick_evaluations(evaluations));
    const bool reusable = !get_helpers_.get_helpers().empty();
    return placed_moves{.rewrites = std::move(rewrites),
                        .inlinable = inlinable,
                        .merges = std::move(merges),
                        .evaluations = std::move(evaluations),
                        .reusable = reusable};
}

#undef PLACED_MOVE_LISTER_TEMPLATE
#undef PLACED_MOVE_LISTER

#endif
