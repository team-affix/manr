#ifndef DAG_MODEL_INDEXER_HPP
#define DAG_MODEL_INDEXER_HPP

#include <variant>
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"

// Lists a model of shared syntax once, before any write: every node with its content, then every usage, one per
// child slot and one per root slot. From then on the writes keep the lists. Every node must have content of its own.
template<typename IInsertContent, typename IInsertNode, typename IInsertUsage>
struct dag_model_indexer {
    dag_model_indexer(IInsertContent& insert_content, IInsertNode& insert_node, IInsertUsage& insert_usage);
    void index_model(expression& model);
private:
    IInsertContent& insert_content_;
    IInsertNode& insert_node_;
    IInsertUsage& insert_usage_;
};

#define DAG_MODEL_INDEXER_TEMPLATE template<typename IInsertContent, typename IInsertNode, typename IInsertUsage>
#define DAG_MODEL_INDEXER dag_model_indexer<IInsertContent, IInsertNode, IInsertUsage>

DAG_MODEL_INDEXER_TEMPLATE
DAG_MODEL_INDEXER::dag_model_indexer(IInsertContent& insert_content, IInsertNode& insert_node,
                                     IInsertUsage& insert_usage)
    : insert_content_(insert_content)
    , insert_node_(insert_node)
    , insert_usage_(insert_usage) {}

DAG_MODEL_INDEXER_TEMPLATE
void DAG_MODEL_INDEXER::index_model(expression& model) {
    for (const auto& [id, indexed] : model.nodes) {
        insert_content_.insert_content(&model, indexed, id);
        insert_node_.insert_node(&model, id);
    }
    for (const auto& [id, indexed] : model.nodes) {
        const node::call* const call = std::get_if<node::call>(&indexed.content);
        if (call == nullptr) continue;
        for (size_t slot = 0; slot < call->children.size(); ++slot)
            insert_usage_.insert_usage(call->children[slot], dag_usage{.parent = id, .slot = slot});
    }
    for (size_t slot = 0; slot < model.roots.size(); ++slot)
        insert_usage_.insert_usage(model.roots[slot], dag_usage{.parent = std::nullopt, .slot = slot});
}

#undef DAG_MODEL_INDEXER_TEMPLATE
#undef DAG_MODEL_INDEXER

#endif
