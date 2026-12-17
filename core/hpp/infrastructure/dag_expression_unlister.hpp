#ifndef DAG_EXPRESSION_UNLISTER_HPP
#define DAG_EXPRESSION_UNLISTER_HPP

#include <cstddef>
#include <optional>
#include <variant>
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Unlists an expression of shared syntax that the model no longer reaches, the mirror image of the expression lister:
// every usage, one per root slot and one per child slot, then every node with its content. The expression itself is
// left as it is. Calls are unlisted by whoever unlists the expression.
template<typename IEraseUsage, typename IEraseNode, typename IEraseContent>
struct dag_expression_unlister {
    dag_expression_unlister(IEraseUsage& erase_usage, IEraseNode& erase_node, IEraseContent& erase_content);
    void unlist_expression(expression& e);
private:
    IEraseUsage& erase_usage_;
    IEraseNode& erase_node_;
    IEraseContent& erase_content_;
};

#define DAG_EXPRESSION_UNLISTER_TEMPLATE template<typename IEraseUsage, typename IEraseNode, typename IEraseContent>
#define DAG_EXPRESSION_UNLISTER dag_expression_unlister<IEraseUsage, IEraseNode, IEraseContent>

DAG_EXPRESSION_UNLISTER_TEMPLATE
DAG_EXPRESSION_UNLISTER::dag_expression_unlister(IEraseUsage& erase_usage, IEraseNode& erase_node,
                                                 IEraseContent& erase_content)
    : erase_usage_(erase_usage)
    , erase_node_(erase_node)
    , erase_content_(erase_content) {}

DAG_EXPRESSION_UNLISTER_TEMPLATE
void DAG_EXPRESSION_UNLISTER::unlist_expression(expression& e) {
    for (size_t slot = 0; slot < e.roots.size(); ++slot)
        erase_usage_.erase_usage(e.roots[slot], dag_usage{.parent = std::nullopt, .slot = slot});
    for (const auto& [id, unlisted] : e.nodes) {
        const node::call* const call = std::get_if<node::call>(&unlisted.content);
        if (call == nullptr) continue;
        for (size_t slot = 0; slot < call->children.size(); ++slot)
            erase_usage_.erase_usage(call->children[slot], dag_usage{.parent = id, .slot = slot});
    }
    for (const auto& [id, unlisted] : e.nodes) {
        erase_node_.erase_node(id);
        erase_content_.erase_content(&e, unlisted);
    }
}

#undef DAG_EXPRESSION_UNLISTER_TEMPLATE
#undef DAG_EXPRESSION_UNLISTER

#endif
