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
#include "value_objects/dag_usage.hpp"
#include "value_objects/dag_write_plan.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/traced_cut.hpp"

// Plans writing a candidate in a cut's place in shared syntax, without writing: the candidate's body is interned in
// thought, each param standing for the cut's input at its index (an edge, then a param of the expression), so each of
// its nodes is an existing node (reused) or a new one, equal new ones counted once (added). Then the new nodes' edges
// and the chosen usages, moved from the cut's root to the candidate's, change how many usages each node has, and every
// node left with none is freed, down from the root. A parent whose content the write makes equal to another node's
// would merge into it and free one node more; that is left out, so the plan never saves more than the write does.
// Returns nothing when the candidate has no body or its root would be the cut's root, which changes nothing, or one of
// the parents of the chosen usages, which would make a cycle.
template<typename IReadInputs, typename IFindNode, typename IGetUsages>
struct dag_write_planner {
    dag_write_planner(IReadInputs& read_inputs, IFindNode& find_node, IGetUsages& get_usages);
    std::optional<dag_write_plan> plan_write(const traced_cut& traced, const std::vector<dag_usage>& usages,
                                             const function_definition& candidate) const;
private:
    // The state of one plan: the node each body node would be, the new nodes by content, and how many usages each
    // existing node would gain, or lose.
    struct simulation {
        std::unordered_map<node_id, node_id> interned;
        std::map<node, node_id> created;
        std::unordered_map<node_id, long long> usage_changes;
        node_id next_created;
    };
    // New nodes are named from the top of the IDs down, far from any made: an ID above `next_created` is new.
    static constexpr node_id k_first_created = std::numeric_limits<node_id>::max();

    node_id visit_node(const expression& body, node_id id, const expression& into, const std::vector<node>& arguments,
                       simulation& simulated, dag_write_plan& planned) const;
    IReadInputs& read_inputs_;
    IFindNode& find_node_;
    IGetUsages& get_usages_;
};

#define DAG_WRITE_PLANNER_TEMPLATE template<typename IReadInputs, typename IFindNode, typename IGetUsages>
#define DAG_WRITE_PLANNER dag_write_planner<IReadInputs, IFindNode, IGetUsages>

DAG_WRITE_PLANNER_TEMPLATE
DAG_WRITE_PLANNER::dag_write_planner(IReadInputs& read_inputs, IFindNode& find_node, IGetUsages& get_usages)
    : read_inputs_(read_inputs)
    , find_node_(find_node)
    , get_usages_(get_usages) {}

DAG_WRITE_PLANNER_TEMPLATE
std::optional<dag_write_plan> DAG_WRITE_PLANNER::plan_write(const traced_cut& traced,
                                                            const std::vector<dag_usage>& usages,
                                                            const function_definition& candidate) const {
    if (candidate.expression == nullptr) return std::nullopt;
    const expression& into = *traced.cut.expression;
    const std::vector<node> arguments = read_inputs_.read_inputs(into, traced.region);
    simulation simulated{.interned = {}, .created = {}, .usage_changes = {}, .next_created = k_first_created};
    dag_write_plan planned{.added = 0, .freed = {}, .reused = {}};
    const expression& body = *candidate.expression;
    const node_id root = visit_node(body, body.roots.front(), into, arguments, simulated, planned);
    const node_id cut_root = traced.cut.root;
    if (root == cut_root) return std::nullopt;
    for (const dag_usage& usage : usages) {
        if (!usage.parent.has_value()) continue;
        const bool cycle = usage.parent.value() == root || std::find(planned.reused.begin(), planned.reused.end(),
                                                                       usage.parent.value()) != planned.reused.end();
        if (cycle) return std::nullopt;
    }
    const long long moved = static_cast<long long>(usages.size());
    const bool root_exists = root <= simulated.next_created;
    if (root_exists) simulated.usage_changes[root] += moved;
    simulated.usage_changes[cut_root] -= moved;
    std::vector<node_id> pending{cut_root};
    while (!pending.empty()) {
        const node_id id = pending.back();
        pending.pop_back();
        const long long usage_count =
            static_cast<long long>(get_usages_.get_usages(id).size()) + simulated.usage_changes[id];
        if (usage_count != 0) continue;
        planned.freed.push_back(id);
        const node::call* const call = std::get_if<node::call>(&into.nodes.at(id).content);
        if (call == nullptr) continue;
        for (const node_id child : call->children) {
            --simulated.usage_changes[child];
            pending.push_back(child);
        }
    }
    return planned;
}

// Recursive.
DAG_WRITE_PLANNER_TEMPLATE
node_id DAG_WRITE_PLANNER::visit_node(const expression& body, node_id id, const expression& into,
                                      const std::vector<node>& arguments, simulation& simulated,
                                      dag_write_plan& planned) const {
    const auto found = simulated.interned.find(id);
    if (found != simulated.interned.end()) return found->second;
    const node& visited = body.nodes.at(id);
    node content{.content = node::param{.index = 0}};
    bool reads_created = false;
    if (const node::param* const param = std::get_if<node::param>(&visited.content)) {
        content = arguments.at(param->index);
    } else {
        const node::call& call = std::get<node::call>(visited.content);
        node::call copied{.definition = call.definition, .children = {}};
        for (const node_id child : call.children) {
            const node_id became = visit_node(body, child, into, arguments, simulated, planned);
            reads_created = reads_created || became > simulated.next_created;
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
        simulated.interned.emplace(id, existing.value());
        return existing.value();
    }
    const auto created_before = simulated.created.find(content);
    if (created_before != simulated.created.end()) {
        simulated.interned.emplace(id, created_before->second);
        return created_before->second;
    }
    const node_id created = simulated.next_created--;
    ++planned.added;
    if (const node::call* const call = std::get_if<node::call>(&content.content)) {
        for (const node_id child : call->children) {
            const bool child_exists = child <= simulated.next_created;
            if (child_exists) ++simulated.usage_changes[child];
        }
    }
    simulated.created.emplace(std::move(content), created);
    simulated.interned.emplace(id, created);
    return created;
}

#undef DAG_WRITE_PLANNER_TEMPLATE
#undef DAG_WRITE_PLANNER

#endif
