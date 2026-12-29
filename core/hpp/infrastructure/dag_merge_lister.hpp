#ifndef DAG_MERGE_LISTER_HPP
#define DAG_MERGE_LISTER_HPP

#include <set>
#include <unordered_set>
#include <vector>
#include "infrastructure/dag_node_walker.hpp"
#include "value_objects/dag_merge.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Lists the merges of a node of shared syntax: one per other node of its expression whose bits equal it in every
// given evaluation, taking every usage of the node but those whose parent the partner reaches, which would make a
// cycle. A partner left no usage is no merge. In the partners' order.
template<typename IFindPartners, typename IGetUsages, typename IWalkNodes>
struct dag_merge_lister {
    dag_merge_lister(IFindPartners& find_partners, IGetUsages& get_usages, IWalkNodes& walk_nodes);
    std::vector<dag_merge> list_merges(const expression& e, node_id id, const std::vector<evaluation*>& evaluations);
private:
    IFindPartners& find_partners_;
    IGetUsages& get_usages_;
    IWalkNodes& walk_nodes_;
};

#define DAG_MERGE_LISTER_TEMPLATE template<typename IFindPartners, typename IGetUsages, typename IWalkNodes>
#define DAG_MERGE_LISTER dag_merge_lister<IFindPartners, IGetUsages, IWalkNodes>

DAG_MERGE_LISTER_TEMPLATE
DAG_MERGE_LISTER::dag_merge_lister(IFindPartners& find_partners, IGetUsages& get_usages, IWalkNodes& walk_nodes)
    : find_partners_(find_partners)
    , get_usages_(get_usages)
    , walk_nodes_(walk_nodes) {}

DAG_MERGE_LISTER_TEMPLATE
std::vector<dag_merge> DAG_MERGE_LISTER::list_merges(const expression& e, node_id id,
                                                     const std::vector<evaluation*>& evaluations) {
    std::vector<dag_merge> merges;
    if (evaluations.empty()) return merges;
    const std::set<dag_usage>& all = get_usages_.get_usages(id);
    for (const node_id partner : find_partners_.find_partners(e, id, evaluations)) {
        const std::vector<node_id> below = walk_nodes_.walk_nodes(e, partner, {}, k_core_default_walk_limit).inside;
        const std::unordered_set<node_id> reached(below.begin(), below.end());
        dag_merge merge{.partner = partner, .usages = {}};
        for (const dag_usage& usage : all)
            if (!usage.parent.has_value() || !reached.contains(usage.parent.value())) merge.usages.push_back(usage);
        if (merge.usages.empty()) continue;
        merges.push_back(std::move(merge));
    }
    return merges;
}

#undef DAG_MERGE_LISTER_TEMPLATE
#undef DAG_MERGE_LISTER

#endif
