#ifndef DAG_MERGE_PERTURBER_HPP
#define DAG_MERGE_PERTURBER_HPP

#include <cstddef>
#include <iterator>
#include <optional>
#include <set>
#include <unordered_set>
#include <utility>
#include <vector>
#include "value_objects/choice_options.hpp"
#include "value_objects/dag_simulation.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/dag_merge.hpp"
#include "value_objects/dag_write_plan.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Merges two nodes of shared syntax that compute the same bits: a node of what the model reaches is chosen, every one
// as likely, and one of its merges, every one as likely, as the lister gives them. The move saves the nodes it frees,
// as its plan counts them, and is accepted by its gain, as a candidate is; it never adds a node or a step. Returns whether the model changed.
template<typename IGetNodeCount, typename IGetNode, typename IListEvaluations, typename IPickEvaluations,
         typename IListMerges, typename IPlanCascade, typename IAcceptMove, typename IMergeNodes, typename IChoose>
struct dag_merge_perturber {
    dag_merge_perturber(IGetNodeCount& get_node_count, IGetNode& get_node, IListEvaluations& list_evaluations,
                        IPickEvaluations& pick_evaluations, IListMerges& list_merges, IPlanCascade& plan_cascade,
                        IAcceptMove& accept_move, IMergeNodes& merge_nodes, IChoose& choose);
    bool perturb_merge(expression& model);
private:
    IGetNodeCount& get_node_count_;
    IGetNode& get_node_;
    IListEvaluations& list_evaluations_;
    IPickEvaluations& pick_evaluations_;
    IListMerges& list_merges_;
    IPlanCascade& plan_cascade_;
    IAcceptMove& accept_move_;
    IMergeNodes& merge_nodes_;
    IChoose& choose_;
};

#define DAG_MERGE_PERTURBER_TEMPLATE                                                                                 \
    template<typename IGetNodeCount, typename IGetNode, typename IListEvaluations, typename IPickEvaluations,       \
             typename IListMerges, typename IPlanCascade, typename IAcceptMove, typename IMergeNodes,               \
             typename IChoose>
#define DAG_MERGE_PERTURBER                                                                                          \
    dag_merge_perturber<IGetNodeCount, IGetNode, IListEvaluations, IPickEvaluations, IListMerges, IPlanCascade,     \
                        IAcceptMove, IMergeNodes, IChoose>

DAG_MERGE_PERTURBER_TEMPLATE
DAG_MERGE_PERTURBER::dag_merge_perturber(IGetNodeCount& get_node_count, IGetNode& get_node,
                                         IListEvaluations& list_evaluations, IPickEvaluations& pick_evaluations,
                                         IListMerges& list_merges, IPlanCascade& plan_cascade,
                                         IAcceptMove& accept_move, IMergeNodes& merge_nodes, IChoose& choose)
    : get_node_count_(get_node_count)
    , get_node_(get_node)
    , list_evaluations_(list_evaluations)
    , pick_evaluations_(pick_evaluations)
    , list_merges_(list_merges)
    , plan_cascade_(plan_cascade)
    , accept_move_(accept_move)
    , merge_nodes_(merge_nodes)
    , choose_(choose) {}

DAG_MERGE_PERTURBER_TEMPLATE
bool DAG_MERGE_PERTURBER::perturb_merge(expression&) {
    const size_t node_count = get_node_count_.get_node_count();
    if (node_count == 0) return false;
    const size_t chosen = choose_.choose(choice_options{.count = node_count, .weights = {}});
    const auto [e, id] = get_node_.get_node(chosen);
    const std::vector<std::pair<evaluation*, record*>> listed = list_evaluations_.list_evaluations(e);
    const std::vector<dag_merge> merges =
        list_merges_.list_merges(*e, id, pick_evaluations_.pick_evaluations(listed));
    if (merges.empty()) return false;
    const dag_merge& merge = merges[choose_.choose(choice_options{.count = merges.size(), .weights = {}})];
    dag_simulation simulated{.usage_changes = {}, .callers = {}};
    const long long moved = static_cast<long long>(merge.usages.size());
    simulated.usage_changes[merge.partner] += moved;
    simulated.usage_changes[id] -= moved;
    dag_write_plan planned{.added = 0, .freed = {}, .helper_nodes_added = 0, .helper_nodes_freed = 0};
    plan_cascade_.plan_cascade(*e, id, simulated, planned);
    const long long gain = static_cast<long long>(planned.freed.size() + planned.helper_nodes_freed);
    if (!accept_move_.accept_move(gain)) return false;
    merge_nodes_.merge_nodes(*e, merge.usages, merge.partner, listed);
    return true;
}

#undef DAG_MERGE_PERTURBER_TEMPLATE
#undef DAG_MERGE_PERTURBER

#endif
