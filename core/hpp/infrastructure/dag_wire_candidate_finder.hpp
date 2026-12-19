#ifndef DAG_WIRE_CANDIDATE_FINDER_HPP
#define DAG_WIRE_CANDIDATE_FINDER_HPP

#include <optional>
#include <set>
#include <unordered_set>
#include <vector>
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/traced_cut.hpp"

// Finds the candidates for a wire of a cut of shared syntax: every node of the cut's expression that is neither in
// the cut (its root and interior, which a replacement takes) nor depends on its root (which would make a cycle), in
// the order of their IDs. The frontier is among them. A node depends on the root if the root is under it: it is found
// by walking up the usages from the root.
template<typename IGetUsages>
struct dag_wire_candidate_finder {
    dag_wire_candidate_finder(IGetUsages& get_usages);
    std::vector<node_id> find_candidates(const traced_cut& traced) const;
private:
    IGetUsages& get_usages_;
};

#define DAG_WIRE_CANDIDATE_FINDER_TEMPLATE template<typename IGetUsages>
#define DAG_WIRE_CANDIDATE_FINDER dag_wire_candidate_finder<IGetUsages>

DAG_WIRE_CANDIDATE_FINDER_TEMPLATE
DAG_WIRE_CANDIDATE_FINDER::dag_wire_candidate_finder(IGetUsages& get_usages)
    : get_usages_(get_usages) {}

DAG_WIRE_CANDIDATE_FINDER_TEMPLATE
std::vector<node_id> DAG_WIRE_CANDIDATE_FINDER::find_candidates(const traced_cut& traced) const {
    std::unordered_set<node_id> excluded(traced.region.interior.begin(), traced.region.interior.end());
    excluded.insert(traced.cut.root);
    std::vector<node_id> above{traced.cut.root};
    while (!above.empty()) {
        const node_id below = above.back();
        above.pop_back();
        for (const dag_usage& usage : get_usages_.get_usages(below)) {
            if (!usage.parent.has_value()) continue;
            if (!excluded.insert(usage.parent.value()).second) continue;
            above.push_back(usage.parent.value());
        }
    }
    std::vector<node_id> candidates;
    for (const auto& [id, inner] : traced.cut.expression->nodes)
        if (!excluded.contains(id)) candidates.push_back(id);
    return candidates;
}

#undef DAG_WIRE_CANDIDATE_FINDER_TEMPLATE
#undef DAG_WIRE_CANDIDATE_FINDER

#endif
