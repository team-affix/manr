#ifndef DAG_MERGE_PERTURBER_HPP
#define DAG_MERGE_PERTURBER_HPP

#include <cstddef>
#include <iterator>
#include <optional>
#include <set>
#include <unordered_set>
#include <utility>
#include <vector>
#include "infrastructure/dag_node_walker.hpp"
#include "value_objects/dag_simulation.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/dag_walk.hpp"
#include "value_objects/dag_write_plan.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Merges two nodes of shared syntax that compute the same bits: a node of what the model reaches is drawn, every one
// as likely, and one of the other nodes of its expression whose bits equal it in every evaluation is drawn as its
// partner. All of the node's usages, or one drawn at random, are pointed at the partner, leaving out any whose parent
// the partner reaches, which would make a cycle. The move saves the nodes it frees, as its plan counts them, and is
// accepted by its gain, as a candidate is; it never adds a node or a step. Returns whether the model changed.
template<typename IGetNodeCount, typename IGetNode, typename IListEvaluations, typename IFindPartners,
         typename IGetUsages, typename IWalkNodes, typename IPlanCascade, typename IAcceptMove, typename IMergeNodes,
         typename IDraw>
struct dag_merge_perturber {
    dag_merge_perturber(IGetNodeCount& get_node_count, IGetNode& get_node, IListEvaluations& list_evaluations,
                        IFindPartners& find_partners, IGetUsages& get_usages, IWalkNodes& walk_nodes,
                        IPlanCascade& plan_cascade, IAcceptMove& accept_move, IMergeNodes& merge_nodes,
                        IDraw& draw, size_t all_usages_permille);
    bool perturb_merge(expression& model);
private:
    IGetNodeCount& get_node_count_;
    IGetNode& get_node_;
    IListEvaluations& list_evaluations_;
    IFindPartners& find_partners_;
    IGetUsages& get_usages_;
    IWalkNodes& walk_nodes_;
    IPlanCascade& plan_cascade_;
    IAcceptMove& accept_move_;
    IMergeNodes& merge_nodes_;
    IDraw& draw_;
    size_t all_usages_permille_;
};

#define DAG_MERGE_PERTURBER_TEMPLATE                                                                                 \
    template<typename IGetNodeCount, typename IGetNode, typename IListEvaluations, typename IFindPartners,           \
             typename IGetUsages, typename IWalkNodes, typename IPlanCascade, typename IAcceptMove,                  \
             typename IMergeNodes, typename IDraw>
#define DAG_MERGE_PERTURBER                                                                                          \
    dag_merge_perturber<IGetNodeCount, IGetNode, IListEvaluations, IFindPartners, IGetUsages, IWalkNodes,            \
                        IPlanCascade, IAcceptMove, IMergeNodes, IDraw>

DAG_MERGE_PERTURBER_TEMPLATE
DAG_MERGE_PERTURBER::dag_merge_perturber(IGetNodeCount& get_node_count, IGetNode& get_node,
                                         IListEvaluations& list_evaluations, IFindPartners& find_partners,
                                         IGetUsages& get_usages, IWalkNodes& walk_nodes, IPlanCascade& plan_cascade,
                                         IAcceptMove& accept_move, IMergeNodes& merge_nodes, IDraw& draw,
                                         size_t all_usages_permille)
    : get_node_count_(get_node_count)
    , get_node_(get_node)
    , list_evaluations_(list_evaluations)
    , find_partners_(find_partners)
    , get_usages_(get_usages)
    , walk_nodes_(walk_nodes)
    , plan_cascade_(plan_cascade)
    , accept_move_(accept_move)
    , merge_nodes_(merge_nodes)
    , draw_(draw)
    , all_usages_permille_(all_usages_permille) {}

DAG_MERGE_PERTURBER_TEMPLATE
bool DAG_MERGE_PERTURBER::perturb_merge(expression&) {
    const size_t node_count = get_node_count_.get_node_count();
    if (node_count == 0) return false;
    const auto [e, id] = get_node_.get_node(draw_.draw(node_count));
    const std::vector<std::pair<evaluation*, record*>> listed = list_evaluations_.list_evaluations(e);
    std::vector<evaluation*> evaluations;
    for (const auto& [found, root] : listed)
        evaluations.push_back(found);
    if (evaluations.empty()) return false;
    const std::vector<node_id> partners = find_partners_.find_partners(*e, id, evaluations);
    if (partners.empty()) return false;
    const node_id partner = partners[draw_.draw(partners.size())];
    const std::set<dag_usage>& all = get_usages_.get_usages(id);
    const bool every_usage = all.size() == 1 || draw_.draw(1000) < all_usages_permille_;
    std::vector<dag_usage> drawn(all.begin(), all.end());
    if (!every_usage) drawn = {*std::next(all.begin(), static_cast<long>(draw_.draw(all.size())))};
    const std::vector<node_id> below = walk_nodes_.walk_nodes(*e, partner, {}, k_core_default_walk_limit).inside;
    const std::unordered_set<node_id> reached(below.begin(), below.end());
    std::vector<dag_usage> usages;
    for (const dag_usage& usage : drawn)
        if (!usage.parent.has_value() || !reached.contains(usage.parent.value())) usages.push_back(usage);
    if (usages.empty()) return false;
    dag_simulation simulated{.usage_changes = {}, .callers = {}};
    const long long moved = static_cast<long long>(usages.size());
    simulated.usage_changes[partner] += moved;
    simulated.usage_changes[id] -= moved;
    dag_write_plan planned{.added = 0, .freed = {}, .reused = {}, .helper_nodes_added = 0, .helper_nodes_freed = 0};
    plan_cascade_.plan_cascade(*e, id, simulated, planned);
    const long long gain = static_cast<long long>(planned.freed.size() + planned.helper_nodes_freed);
    if (!accept_move_.accept_move(gain)) return false;
    merge_nodes_.merge_nodes(*e, usages, partner, listed);
    return true;
}

#undef DAG_MERGE_PERTURBER_TEMPLATE
#undef DAG_MERGE_PERTURBER

#endif
