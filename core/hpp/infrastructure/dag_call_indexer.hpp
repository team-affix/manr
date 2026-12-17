#ifndef DAG_CALL_INDEXER_HPP
#define DAG_CALL_INDEXER_HPP

#include <variant>
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Lists a node of shared syntax as a call of a helper, if it is one, the mirror image of the call unindexer: the call,
// and one caller more for the helper. A helper reached for the first time has its whole expression listed, and each of
// its own calls of a helper in turn. Recursive, one helper deeper at a time.
template<typename IInsertCall, typename IGetCallers, typename ISetCallers, typename IListExpression>
struct dag_call_indexer {
    dag_call_indexer(IInsertCall& insert_call, IGetCallers& get_callers, ISetCallers& set_callers,
                     IListExpression& list_expression);
    void index_call(expression& e, node_id id);
private:
    IInsertCall& insert_call_;
    IGetCallers& get_callers_;
    ISetCallers& set_callers_;
    IListExpression& list_expression_;
};

#define DAG_CALL_INDEXER_TEMPLATE                                                                                    \
    template<typename IInsertCall, typename IGetCallers, typename ISetCallers, typename IListExpression>
#define DAG_CALL_INDEXER dag_call_indexer<IInsertCall, IGetCallers, ISetCallers, IListExpression>

DAG_CALL_INDEXER_TEMPLATE
DAG_CALL_INDEXER::dag_call_indexer(IInsertCall& insert_call, IGetCallers& get_callers, ISetCallers& set_callers,
                                   IListExpression& list_expression)
    : insert_call_(insert_call)
    , get_callers_(get_callers)
    , set_callers_(set_callers)
    , list_expression_(list_expression) {}

DAG_CALL_INDEXER_TEMPLATE
void DAG_CALL_INDEXER::index_call(expression& e, node_id id) {
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    if (call == nullptr || call->definition->expression == nullptr) return;
    insert_call_.insert_call(&e, id);
    expression& callee = *call->definition->expression;
    const size_t callers = get_callers_.get_callers(&callee);
    set_callers_.set_callers(&callee, callers + 1, call->definition);
    if (callers > 0) return;
    list_expression_.list_expression(callee);
    for (const auto& [inner, found] : callee.nodes)
        index_call(callee, inner);
}

#undef DAG_CALL_INDEXER_TEMPLATE
#undef DAG_CALL_INDEXER

#endif
