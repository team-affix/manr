#ifndef DAG_NODE_WRITER_HPP
#define DAG_NODE_WRITER_HPP

#include <optional>
#include <utility>
#include <variant>
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Writes a node into shared syntax: a new node with a new ID, listed, one usage more of each of its children, one per
// slot, and indexed as a call (a helper reached for the first time is listed whole). Nothing is interned: a node with
// the same content as another is a node of its own. A new node has no usage until someone points an edge at it.
template<typename IMakeId, typename IInsertNode, typename IInsertUsage, typename IIndexCall>
struct dag_node_writer {
    dag_node_writer(IMakeId& make_id, IInsertNode& insert_node, IInsertUsage& insert_usage, IIndexCall& index_call);
    node_id write_node(expression& e, const node& content);
private:
    IMakeId& make_id_;
    IInsertNode& insert_node_;
    IInsertUsage& insert_usage_;
    IIndexCall& index_call_;
};

#define DAG_NODE_WRITER_TEMPLATE                                                                                     \
    template<typename IMakeId, typename IInsertNode, typename IInsertUsage, typename IIndexCall>
#define DAG_NODE_WRITER dag_node_writer<IMakeId, IInsertNode, IInsertUsage, IIndexCall>

DAG_NODE_WRITER_TEMPLATE
DAG_NODE_WRITER::dag_node_writer(IMakeId& make_id, IInsertNode& insert_node, IInsertUsage& insert_usage,
                                 IIndexCall& index_call)
    : make_id_(make_id)
    , insert_node_(insert_node)
    , insert_usage_(insert_usage)
    , index_call_(index_call) {}

DAG_NODE_WRITER_TEMPLATE
node_id DAG_NODE_WRITER::write_node(expression& e, const node& content) {
    const node_id id = make_id_.make_id();
    e.nodes.emplace(id, content);
    insert_node_.insert_node(&e, id);
    const node::call* const call = std::get_if<node::call>(&content.content);
    const size_t child_count = call == nullptr ? 0 : call->children.size();
    for (size_t slot = 0; slot < child_count; ++slot)
        insert_usage_.insert_usage(call->children[slot], dag_usage{.parent = id, .slot = slot});
    index_call_.index_call(e, id);
    return id;
}

#undef DAG_NODE_WRITER_TEMPLATE
#undef DAG_NODE_WRITER

#endif
