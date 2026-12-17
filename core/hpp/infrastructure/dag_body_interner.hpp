#ifndef DAG_BODY_INTERNER_HPP
#define DAG_BODY_INTERNER_HPP

#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/dag_interned_body.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Interns a body's syntax into an expression, each of its params standing for the content of the argument at its
// index there, children before parents, so that each node becomes the existing node with its content or a new one. A
// node of the body reached by several paths is interned once. The body is left as it is.
template<typename IInternNode>
struct dag_body_interner {
    dag_body_interner(IInternNode& intern_node);
    dag_interned_body intern_body(const expression& body, expression& into, const std::vector<node>& arguments);
private:
    using map_t = std::unordered_map<node_id, node_id>;

    node_id visit_node(const expression& body, node_id id, expression& into, const std::vector<node>& arguments,
                       map_t& interned, dag_interned_body& made);
    IInternNode& intern_node_;
};

#define DAG_BODY_INTERNER_TEMPLATE template<typename IInternNode>
#define DAG_BODY_INTERNER dag_body_interner<IInternNode>

DAG_BODY_INTERNER_TEMPLATE
DAG_BODY_INTERNER::dag_body_interner(IInternNode& intern_node)
    : intern_node_(intern_node) {}

DAG_BODY_INTERNER_TEMPLATE
dag_interned_body DAG_BODY_INTERNER::intern_body(const expression& body, expression& into,
                                                 const std::vector<node>& arguments) {
    dag_interned_body made{.root = 0, .created = {}};
    map_t interned;
    made.root = visit_node(body, body.roots.front(), into, arguments, interned, made);
    return made;
}

// Recursive.
DAG_BODY_INTERNER_TEMPLATE
node_id DAG_BODY_INTERNER::visit_node(const expression& body, node_id id, expression& into,
                                      const std::vector<node>& arguments, map_t& interned, dag_interned_body& made) {
    const auto found = interned.find(id);
    if (found != interned.end()) return found->second;
    const node& visited = body.nodes.at(id);
    node content{.content = node::param{.index = 0}};
    if (const node::param* const param = std::get_if<node::param>(&visited.content)) {
        content = arguments.at(param->index);
    } else {
        const node::call& call = std::get<node::call>(visited.content);
        node::call copied{.definition = call.definition, .children = {}};
        copied.children.reserve(call.children.size());
        for (const node_id child : call.children)
            copied.children.push_back(visit_node(body, child, into, arguments, interned, made));
        content = node{.content = std::move(copied)};
    }
    const auto [result, created] = intern_node_.intern_node(into, content);
    if (created) made.created.emplace_back(id, result);
    interned.emplace(id, result);
    return result;
}

#undef DAG_BODY_INTERNER_TEMPLATE
#undef DAG_BODY_INTERNER

#endif
