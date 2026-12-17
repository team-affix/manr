#ifndef DAG_MERGE_PARTNER_FINDER_HPP
#define DAG_MERGE_PARTNER_FINDER_HPP

#include <algorithm>
#include <unordered_set>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Finds the other nodes of an expression of shared syntax whose bits equal a node's in every evaluation of the
// expression, so that any of them can stand in for it by the one rule: in the keyed expression, among the nodes keyed
// under the node's hash; in another (a helper, which is small), among all its nodes. Returns them in order of ID.
template<typename IGetKeyed, typename IHashColumns, typename IGetNodes>
struct dag_merge_partner_finder {
    dag_merge_partner_finder(IGetKeyed& get_keyed, IHashColumns& hash_columns, IGetNodes& get_nodes);
    std::vector<node_id> find_partners(const expression& e, node_id id,
                                       const std::vector<evaluation*>& evaluations) const;
private:
    std::vector<node_id> find_keyed(node_id id, const std::vector<evaluation*>& evaluations) const;
    static std::vector<node_id> list_nodes(const expression& e);
    static bool agree(node_id first, node_id second, const std::vector<evaluation*>& evaluations);
    IGetKeyed& get_keyed_;
    IHashColumns& hash_columns_;
    IGetNodes& get_nodes_;
};

#define DAG_MERGE_PARTNER_FINDER_TEMPLATE template<typename IGetKeyed, typename IHashColumns, typename IGetNodes>
#define DAG_MERGE_PARTNER_FINDER dag_merge_partner_finder<IGetKeyed, IHashColumns, IGetNodes>

DAG_MERGE_PARTNER_FINDER_TEMPLATE
DAG_MERGE_PARTNER_FINDER::dag_merge_partner_finder(IGetKeyed& get_keyed, IHashColumns& hash_columns,
                                                   IGetNodes& get_nodes)
    : get_keyed_(get_keyed)
    , hash_columns_(hash_columns)
    , get_nodes_(get_nodes) {}

DAG_MERGE_PARTNER_FINDER_TEMPLATE
std::vector<node_id> DAG_MERGE_PARTNER_FINDER::find_partners(const expression& e, node_id id,
                                                             const std::vector<evaluation*>& evaluations) const {
    const bool keyed = &e == get_keyed_.get_keyed();
    const std::vector<node_id> looked_at = keyed ? find_keyed(id, evaluations) : list_nodes(e);
    std::vector<node_id> partners;
    for (const node_id other : looked_at)
        if (other != id && agree(id, other, evaluations)) partners.push_back(other);
    std::sort(partners.begin(), partners.end());
    return partners;
}

DAG_MERGE_PARTNER_FINDER_TEMPLATE
std::vector<node_id> DAG_MERGE_PARTNER_FINDER::find_keyed(node_id id,
                                                          const std::vector<evaluation*>& evaluations) const {
    const std::unordered_set<node_id>& alike = get_nodes_.get_nodes(hash_columns_.hash_columns(id, evaluations));
    return std::vector<node_id>(alike.begin(), alike.end());
}

DAG_MERGE_PARTNER_FINDER_TEMPLATE
std::vector<node_id> DAG_MERGE_PARTNER_FINDER::list_nodes(const expression& e) {
    std::vector<node_id> listed;
    listed.reserve(e.nodes.size());
    for (const auto& [id, found] : e.nodes)
        listed.push_back(id);
    return listed;
}

DAG_MERGE_PARTNER_FINDER_TEMPLATE
bool DAG_MERGE_PARTNER_FINDER::agree(node_id first, node_id second, const std::vector<evaluation*>& evaluations) {
    for (const evaluation* const compared : evaluations)
        if (compared->records.at(first).outputs != compared->records.at(second).outputs) return false;
    return true;
}

#undef DAG_MERGE_PARTNER_FINDER_TEMPLATE
#undef DAG_MERGE_PARTNER_FINDER

#endif
