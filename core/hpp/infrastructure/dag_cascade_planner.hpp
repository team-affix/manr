#ifndef DAG_CASCADE_PLANNER_HPP
#define DAG_CASCADE_PLANNER_HPP

#include <cstddef>
#include <unordered_set>
#include <variant>
#include <vector>
#include "value_objects/dag_simulation.hpp"
#include "value_objects/dag_write_plan.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Plans what a write in shared syntax frees, without writing, once the write's usage changes are simulated: a node
// whose usages, as listed and as changed, come to none is freed, and each of its children loses one usage per slot and
// is looked at in turn, starting from the node the write takes usages from. A freed call of a helper is one call fewer
// for the helper, and a helper reached by no call is freed whole, with its own calls of helpers. The plan gets the
// freed nodes of the expression, each before its children, and the nodes of the helpers freed.
template<typename IGetUsages, typename IGetCallers>
struct dag_cascade_planner {
    dag_cascade_planner(IGetUsages& get_usages, IGetCallers& get_callers);
    void plan_cascade(const expression& e, node_id from, dag_simulation& simulated, dag_write_plan& planned) const;
private:
    void take_call(const node& taken, dag_simulation& simulated, dag_write_plan& planned) const;
    IGetUsages& get_usages_;
    IGetCallers& get_callers_;
};

#define DAG_CASCADE_PLANNER_TEMPLATE template<typename IGetUsages, typename IGetCallers>
#define DAG_CASCADE_PLANNER dag_cascade_planner<IGetUsages, IGetCallers>

DAG_CASCADE_PLANNER_TEMPLATE
DAG_CASCADE_PLANNER::dag_cascade_planner(IGetUsages& get_usages, IGetCallers& get_callers)
    : get_usages_(get_usages)
    , get_callers_(get_callers) {}

DAG_CASCADE_PLANNER_TEMPLATE
void DAG_CASCADE_PLANNER::plan_cascade(const expression& e, node_id from, dag_simulation& simulated,
                                       dag_write_plan& planned) const {
    std::vector<node_id> pending{from};
    std::unordered_set<node_id> freed_before;
    while (!pending.empty()) {
        const node_id id = pending.back();
        pending.pop_back();
        const long long usage_count =
            static_cast<long long>(get_usages_.get_usages(id).size()) + simulated.usage_changes[id];
        if (usage_count != 0 || !freed_before.insert(id).second) continue;
        planned.freed.push_back(id);
        const node& freed = e.nodes.at(id);
        take_call(freed, simulated, planned);
        const node::call* const call = std::get_if<node::call>(&freed.content);
        if (call == nullptr) continue;
        for (const node_id child : call->children) {
            --simulated.usage_changes[child];
            pending.push_back(child);
        }
    }
}

// Takes away the call a freed node makes, if it calls a helper, and with a helper left with no call, its nodes and
// calls. Recursive.
DAG_CASCADE_PLANNER_TEMPLATE
void DAG_CASCADE_PLANNER::take_call(const node& taken, dag_simulation& simulated, dag_write_plan& planned) const {
    const node::call* const call = std::get_if<node::call>(&taken.content);
    if (call == nullptr || call->definition->expression == nullptr) return;
    const expression* const callee = call->definition->expression.get();
    const auto [counted, first] =
        simulated.callers.emplace(callee, static_cast<long long>(get_callers_.get_callers(callee)));
    --counted->second;
    if (counted->second != 0) return;
    planned.helper_nodes_freed += callee->nodes.size();
    for (const auto& [id, inner] : callee->nodes)
        take_call(inner, simulated, planned);
}

#undef DAG_CASCADE_PLANNER_TEMPLATE
#undef DAG_CASCADE_PLANNER

#endif
