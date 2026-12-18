#ifndef DAG_WRITE_PLANNER_HPP
#define DAG_WRITE_PLANNER_HPP

#include <cstddef>
#include <optional>
#include <unordered_map>
#include <variant>
#include <vector>
#include "value_objects/dag_input.hpp"
#include "value_objects/dag_simulation.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/dag_write_plan.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/traced_cut.hpp"

// Plans writing a candidate in a cut's place in shared syntax, without writing: each node of the candidate's body is a
// new node (added), except a param standing for an existing node, an edge of the cut or a param node of its interior,
// which shares that node; a new call of a helper no call reaches yet brings the helper whole, with its own calls of
// helpers. Then the new nodes' edges into existing nodes, and the chosen usages, moved from the cut's root to the
// candidate's, change how many usages each node has, and what is left with none is freed, down from the root: a node
// of the cut that a parent outside it still uses stays. Returns nothing when the candidate has no body, or when it is
// the cut's root itself, a param node read as its own projection, which would change nothing.
template<typename IReadInputs, typename IGetCallers, typename IPlanCascade>
struct dag_write_planner {
    dag_write_planner(IReadInputs& read_inputs, IGetCallers& get_callers, IPlanCascade& plan_cascade);
    std::optional<dag_write_plan> plan_write(const traced_cut& traced, const std::vector<dag_usage>& usages,
                                             const function_definition& candidate) const;
private:
    // Each body node, once visited: the existing node it is, or none if it is new.
    using visited_t = std::unordered_map<node_id, std::optional<node_id>>;
    std::optional<node_id> visit_node(const expression& body, node_id id, const std::vector<dag_input>& inputs,
                                      visited_t& visited, dag_simulation& simulated, dag_write_plan& planned) const;
    void bring_call(const node& brought, dag_simulation& simulated, dag_write_plan& planned) const;
    IReadInputs& read_inputs_;
    IGetCallers& get_callers_;
    IPlanCascade& plan_cascade_;
};

#define DAG_WRITE_PLANNER_TEMPLATE template<typename IReadInputs, typename IGetCallers, typename IPlanCascade>
#define DAG_WRITE_PLANNER dag_write_planner<IReadInputs, IGetCallers, IPlanCascade>

DAG_WRITE_PLANNER_TEMPLATE
DAG_WRITE_PLANNER::dag_write_planner(IReadInputs& read_inputs, IGetCallers& get_callers, IPlanCascade& plan_cascade)
    : read_inputs_(read_inputs)
    , get_callers_(get_callers)
    , plan_cascade_(plan_cascade) {}

DAG_WRITE_PLANNER_TEMPLATE
std::optional<dag_write_plan> DAG_WRITE_PLANNER::plan_write(const traced_cut& traced,
                                                            const std::vector<dag_usage>& usages,
                                                            const function_definition& candidate) const {
    if (candidate.expression == nullptr) return std::nullopt;
    const expression& into = *traced.cut.expression;
    const std::vector<dag_input> inputs = read_inputs_.read_inputs(into, traced.region);
    visited_t visited;
    dag_simulation simulated{.usage_changes = {}, .callers = {}};
    dag_write_plan planned{.added = 0, .freed = {}, .helper_nodes_added = 0, .helper_nodes_freed = 0};
    const expression& body = *candidate.expression;
    const std::optional<node_id> root =
        visit_node(body, body.roots.front(), inputs, visited, simulated, planned);
    const long long moved = static_cast<long long>(usages.size());
    const bool unchanged = root == std::optional<node_id>(traced.cut.root);
    if (unchanged) return std::nullopt;
    if (root.has_value()) simulated.usage_changes[root.value()] += moved;
    simulated.usage_changes[traced.cut.root] -= moved;
    plan_cascade_.plan_cascade(into, traced.cut.root, simulated, planned);
    return planned;
}

// Recursive.
DAG_WRITE_PLANNER_TEMPLATE
std::optional<node_id> DAG_WRITE_PLANNER::visit_node(const expression& body, node_id id,
                                                     const std::vector<dag_input>& inputs, visited_t& visited,
                                                     dag_simulation& simulated, dag_write_plan& planned) const {
    const auto found = visited.find(id);
    if (found != visited.end()) return found->second;
    const node& written = body.nodes.at(id);
    if (const node::param* const param = std::get_if<node::param>(&written.content)) {
        const dag_input& input = inputs.at(param->index);
        const node_id* const shared = std::get_if<node_id>(&input.source);
        const std::optional<node_id> existing =
            shared == nullptr ? std::optional<node_id>() : std::optional<node_id>(*shared);
        if (!existing.has_value()) ++planned.added;
        visited.emplace(id, existing);
        return existing;
    }
    const node::call& call = std::get<node::call>(written.content);
    for (const node_id child : call.children) {
        const std::optional<node_id> became = visit_node(body, child, inputs, visited, simulated, planned);
        if (became.has_value()) ++simulated.usage_changes[became.value()];
    }
    ++planned.added;
    bring_call(written, simulated, planned);
    visited.emplace(id, std::nullopt);
    return std::nullopt;
}

// Adds the call a new node makes, if it calls a helper, and with a helper no call reached before, its nodes and calls.
// Recursive.
DAG_WRITE_PLANNER_TEMPLATE
void DAG_WRITE_PLANNER::bring_call(const node& brought, dag_simulation& simulated, dag_write_plan& planned) const {
    const node::call* const call = std::get_if<node::call>(&brought.content);
    if (call == nullptr || call->definition->expression == nullptr) return;
    const expression* const callee = call->definition->expression.get();
    const auto counted =
        simulated.callers.emplace(callee, static_cast<long long>(get_callers_.get_callers(callee))).first;
    ++counted->second;
    if (counted->second != 1) return;
    planned.helper_nodes_added += callee->nodes.size();
    for (const auto& [id, inner] : callee->nodes)
        bring_call(inner, simulated, planned);
}

#undef DAG_WRITE_PLANNER_TEMPLATE
#undef DAG_WRITE_PLANNER

#endif
