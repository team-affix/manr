#ifndef DAG_EXPRESSION_LISTER_HPP
#define DAG_EXPRESSION_LISTER_HPP

#include <variant>
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"

// Lists an expression of shared syntax that the model has just come to reach, the mirror image of the expression
// unlister: every node with its content, then every usage, one per child slot and one per root slot. From then on the
// writes keep the lists. Every node must have content of its own. Calls are listed by whoever lists the expression.
template<typename IInsertContent, typename IInsertNode, typename IInsertUsage>
struct dag_expression_lister {
    dag_expression_lister(IInsertContent& insert_content, IInsertNode& insert_node, IInsertUsage& insert_usage);
    void list_expression(expression& e);
private:
    IInsertContent& insert_content_;
    IInsertNode& insert_node_;
    IInsertUsage& insert_usage_;
};

#define DAG_EXPRESSION_LISTER_TEMPLATE template<typename IInsertContent, typename IInsertNode, typename IInsertUsage>
#define DAG_EXPRESSION_LISTER dag_expression_lister<IInsertContent, IInsertNode, IInsertUsage>

DAG_EXPRESSION_LISTER_TEMPLATE
DAG_EXPRESSION_LISTER::dag_expression_lister(IInsertContent& insert_content, IInsertNode& insert_node,
                                     IInsertUsage& insert_usage)
    : insert_content_(insert_content)
    , insert_node_(insert_node)
    , insert_usage_(insert_usage) {}

DAG_EXPRESSION_LISTER_TEMPLATE
void DAG_EXPRESSION_LISTER::list_expression(expression& e) {
    for (const auto& [id, indexed] : e.nodes) {
        insert_content_.insert_content(&e, indexed, id);
        insert_node_.insert_node(&e, id);
    }
    for (const auto& [id, indexed] : e.nodes) {
        const node::call* const call = std::get_if<node::call>(&indexed.content);
        if (call == nullptr) continue;
        for (size_t slot = 0; slot < call->children.size(); ++slot)
            insert_usage_.insert_usage(call->children[slot], dag_usage{.parent = id, .slot = slot});
    }
    for (size_t slot = 0; slot < e.roots.size(); ++slot)
        insert_usage_.insert_usage(e.roots[slot], dag_usage{.parent = std::nullopt, .slot = slot});
}

#undef DAG_EXPRESSION_LISTER_TEMPLATE
#undef DAG_EXPRESSION_LISTER

#endif
