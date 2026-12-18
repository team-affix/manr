#ifndef DAG_BODY_WRITER_HPP
#define DAG_BODY_WRITER_HPP

#include <unordered_map>
#include <variant>
#include <vector>
#include "value_objects/dag_input.hpp"
#include "value_objects/dag_written_body.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Writes a body's syntax into an expression, children before parents, each call as a new node: a param of the body
// that stands for an existing node is that node, so the body shares it, and one that stands for a param of the
// expression is a new param node. A node of the body reached by several paths is written once. The body is left as it
// is.
template<typename IWriteNode>
struct dag_body_writer {
    dag_body_writer(IWriteNode& write_node);
    dag_written_body write_body(const expression& body, expression& into, const std::vector<dag_input>& inputs);
private:
    using map_t = std::unordered_map<node_id, node_id>;
    node_id visit_node(const expression& body, node_id id, expression& into, const std::vector<dag_input>& inputs,
                       map_t& written, dag_written_body& made);
    IWriteNode& write_node_;
};

#define DAG_BODY_WRITER_TEMPLATE template<typename IWriteNode>
#define DAG_BODY_WRITER dag_body_writer<IWriteNode>

DAG_BODY_WRITER_TEMPLATE
DAG_BODY_WRITER::dag_body_writer(IWriteNode& write_node)
    : write_node_(write_node) {}

DAG_BODY_WRITER_TEMPLATE
dag_written_body DAG_BODY_WRITER::write_body(const expression& body, expression& into,
                                             const std::vector<dag_input>& inputs) {
    dag_written_body made{.root = 0, .created = {}};
    map_t written;
    made.root = visit_node(body, body.roots.front(), into, inputs, written, made);
    return made;
}

// Recursive.
DAG_BODY_WRITER_TEMPLATE
node_id DAG_BODY_WRITER::visit_node(const expression& body, node_id id, expression& into,
                                    const std::vector<dag_input>& inputs, map_t& written, dag_written_body& made) {
    const auto found = written.find(id);
    if (found != written.end()) return found->second;
    const node& visited = body.nodes.at(id);
    node content{.content = node::param{.index = 0}};
    if (const node::param* const param = std::get_if<node::param>(&visited.content)) {
        const dag_input& input = inputs.at(param->index);
        if (const node_id* const shared = std::get_if<node_id>(&input.source)) {
            written.emplace(id, *shared);
            return *shared;
        }
        content = node{.content = std::get<node::param>(input.source)};
    } else {
        const node::call& call = std::get<node::call>(visited.content);
        node::call copied{.definition = call.definition, .children = {}};
        copied.children.reserve(call.children.size());
        for (const node_id child : call.children)
            copied.children.push_back(visit_node(body, child, into, inputs, written, made));
        content = node{.content = std::move(copied)};
    }
    const node_id result = write_node_.write_node(into, content);
    made.created.emplace_back(id, result);
    written.emplace(id, result);
    return result;
}

#undef DAG_BODY_WRITER_TEMPLATE
#undef DAG_BODY_WRITER

#endif
