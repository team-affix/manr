#ifndef DAG_CALL_UNINDEXER_HPP
#define DAG_CALL_UNINDEXER_HPP

#include <variant>
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Unlists a node of shared syntax as a call of a helper, if it is one, the mirror image of the call indexer: a helper
// losing its last caller has each of its own calls of a helper unlisted in turn and its whole expression unlisted
// first; then the helper has one caller fewer, and the call is unlisted. Recursive, one helper deeper at a time.
template<typename IGetCallers, typename IUnlistExpression, typename ISetCallers, typename IEraseCall>
struct dag_call_unindexer {
    dag_call_unindexer(IGetCallers& get_callers, IUnlistExpression& unlist_expression, ISetCallers& set_callers,
                       IEraseCall& erase_call);
    void unindex_call(expression& e, node_id id);
private:
    IGetCallers& get_callers_;
    IUnlistExpression& unlist_expression_;
    ISetCallers& set_callers_;
    IEraseCall& erase_call_;
};

#define DAG_CALL_UNINDEXER_TEMPLATE                                                                                  \
    template<typename IGetCallers, typename IUnlistExpression, typename ISetCallers, typename IEraseCall>
#define DAG_CALL_UNINDEXER dag_call_unindexer<IGetCallers, IUnlistExpression, ISetCallers, IEraseCall>

DAG_CALL_UNINDEXER_TEMPLATE
DAG_CALL_UNINDEXER::dag_call_unindexer(IGetCallers& get_callers, IUnlistExpression& unlist_expression,
                                       ISetCallers& set_callers, IEraseCall& erase_call)
    : get_callers_(get_callers)
    , unlist_expression_(unlist_expression)
    , set_callers_(set_callers)
    , erase_call_(erase_call) {}

DAG_CALL_UNINDEXER_TEMPLATE
void DAG_CALL_UNINDEXER::unindex_call(expression& e, node_id id) {
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    if (call == nullptr || call->definition->expression == nullptr) return;
    expression& callee = *call->definition->expression;
    const size_t callers = get_callers_.get_callers(&callee);
    if (callers == 1) {
        for (const auto& [inner, found] : callee.nodes)
            unindex_call(callee, inner);
        unlist_expression_.unlist_expression(callee);
    }
    set_callers_.set_callers(&callee, callers - 1, call->definition);
    erase_call_.erase_call(id);
}

#undef DAG_CALL_UNINDEXER_TEMPLATE
#undef DAG_CALL_UNINDEXER

#endif
