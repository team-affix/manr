#ifndef DAG_WRITE_PLANNER_HPP
#define DAG_WRITE_PLANNER_HPP

#include <algorithm>
#include <cstddef>
#include <limits>
#include <map>
#include <optional>
#include <unordered_map>
#include <variant>
#include <vector>
#include "value_objects/dag_simulation.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/dag_write_plan.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/traced_cut.hpp"

// Plans writing a candidate in a cut's place in shared syntax, without writing: the candidate's body is interned in
// thought, each param standing for the cut's input at its index (an edge, then a param of the expression), so each of
// its nodes is an existing node (reused) or a new one, equal new ones counted once (added); a new call of a helper no
// call reaches yet brings the helper whole, with its own calls of helpers. Then the new nodes' edges and the chosen
// usages, moved from the cut's root to the candidate's, change how many usages each node has, and what is left with
// none is freed, down from the root. A parent whose content the write makes equal to another node's would merge into
// it and free one node more; that is left out, so the plan never saves more than the write does. Returns nothing when
// the candidate has no body or its root would be the cut's root, which changes nothing, or one of the parents of the
// chosen usages, which would make a cycle.
template<typename IReadInputs, typename IFindNode, typename IGetCallers, typename IPlanCascade>
struct dag_write_planner {
    dag_write_planner(IReadInputs& read_inputs, IFindNode& find_node, IGetCallers& get_callers,
                      IPlanCascade& plan_cascade);
    std::optional<dag_write_plan> plan_write(const traced_cut& traced, const std::vector<dag_usage>& usages,
                                             const function_definition& candidate) const;
private:
    // The node each body node would be, and the new nodes by content.
    struct interning {
        std::unordered_map<node_id, node_id> interned;
        std::map<node, node_id> created;
        node_id next_created;
    };
    // New nodes are named from the top of the IDs down, far from any made: an ID above `next_created` is new.
    static constexpr node_id k_first_created = std::numeric_limits<node_id>::max();

    node_id visit_node(const expression& body, node_id id, const expression& into, const std::vector<node>& arguments,
                       interning& interned, dag_simulation& simulated, dag_write_plan& planned) const;
    void bring_call(const node& brought, dag_simulation& simulated, dag_write_plan& planned) const;
    IReadInputs& read_inputs_;
    IFindNode& find_node_;
    IGetCallers& get_callers_;
    IPlanCascade& plan_cascade_;
};

#define DAG_WRITE_PLANNER_TEMPLATE                                                                                   \
    template<typename IReadInputs, typename IFindNode, typename IGetCallers, typename IPlanCascade>
#define DAG_WRITE_PLANNER dag_write_planner<IReadInputs, IFindNode, IGetCallers, IPlanCascade>

DAG_WRITE_PLANNER_TEMPLATE
DAG_WRITE_PLANNER::dag_write_planner(IReadInputs& read_inputs, IFindNode& find_node, IGetCallers& get_callers,
                                     IPlanCascade& plan_cascade)
    : read_inputs_(read_inputs)
    , find_node_(find_node)
    , get_callers_(get_callers)
    , plan_cascade_(plan_cascade) {}

DAG_WRITE_PLANNER_TEMPLATE
std::optional<dag_write_plan> DAG_WRITE_PLANNER::plan_write(const traced_cut& traced,
                                                            const std::vector<dag_usage>& usages,
                                                            const function_definition& candidate) const {
    if (candidate.expression == nullptr) return std::nullopt;
    const expression& into = *traced.cut.expression;
    const std::vector<node> arguments = read_inputs_.read_inputs(into, traced.region);
    interning interned{.interned = {}, .created = {}, .next_created = k_first_created};
    dag_simulation simulated{.usage_changes = {}, .callers = {}};
    dag_write_plan planned{.added = 0, .freed = {}, .reused = {}, .helper_nodes_added = 0, .helper_nodes_freed = 0};
    const expression& body = *candidate.expression;
    const node_id root = visit_node(body, body.roots.front(), into, arguments, interned, simulated, planned);
    const node_id cut_root = traced.cut.root;
    if (root == cut_root) return std::nullopt;
    for (const dag_usage& usage : usages) {
        if (!usage.parent.has_value()) continue;
        const bool cycle = usage.parent.value() == root || std::find(planned.reused.begin(), planned.reused.end(),
                                                                       usage.parent.value()) != planned.reused.end();
        if (cycle) return std::nullopt;
    }
    const long long moved = static_cast<long long>(usages.size());
    const bool root_exists = root <= interned.next_created;
    if (root_exists) simulated.usage_changes[root] += moved;
    simulated.usage_changes[cut_root] -= moved;
    plan_cascade_.plan_cascade(into, cut_root, simulated, planned);
    return planned;
}

// Recursive.
DAG_WRITE_PLANNER_TEMPLATE
node_id DAG_WRITE_PLANNER::visit_node(const expression& body, node_id id, const expression& into,
                                      const std::vector<node>& arguments, interning& interned,
                                      dag_simulation& simulated, dag_write_plan& planned) const {
    const auto found = interned.interned.find(id);
    if (found != interned.interned.end()) return found->second;
    const node& visited = body.nodes.at(id);
    node content{.content = node::param{.index = 0}};
    bool reads_created = false;
    if (const node::param* const param = std::get_if<node::param>(&visited.content)) {
        content = arguments.at(param->index);
    } else {
        const node::call& call = std::get<node::call>(visited.content);
        node::call copied{.definition = call.definition, .children = {}};
        for (const node_id child : call.children) {
            const node_id became = visit_node(body, child, into, arguments, interned, simulated, planned);
            reads_created = reads_created || became > interned.next_created;
            copied.children.push_back(became);
        }
        content = node{.content = std::move(copied)};
    }
    std::optional<node_id> existing = std::nullopt;
    if (!reads_created) existing = find_node_.find_node(&into, content);
    if (existing.has_value()) {
        const bool call = std::holds_alternative<node::call>(content.content);
        const bool listed = std::find(planned.reused.begin(), planned.reused.end(), existing.value())
                            != planned.reused.end();
        if (call && !listed) planned.reused.push_back(existing.value());
        interned.interned.emplace(id, existing.value());
        return existing.value();
    }
    const auto created_before = interned.created.find(content);
    if (created_before != interned.created.end()) {
        interned.interned.emplace(id, created_before->second);
        return created_before->second;
    }
    const node_id created = interned.next_created--;
    ++planned.added;
    if (const node::call* const call = std::get_if<node::call>(&content.content)) {
        for (const node_id child : call->children) {
            const bool child_exists = child <= interned.next_created;
            if (child_exists) ++simulated.usage_changes[child];
        }
    }
    bring_call(content, simulated, planned);
    interned.created.emplace(std::move(content), created);
    interned.interned.emplace(id, created);
    return created;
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
