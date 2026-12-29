#ifndef DAG_MODEL_INDEXER_HPP
#define DAG_MODEL_INDEXER_HPP

#include <utility>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Lists what a model of shared syntax reaches, once, before any write and after it is traced: the model counts as
// reached by one caller (with no definition, so it is no helper), then its whole expression is listed, and each of its
// calls of a helper, which lists every helper it reaches; then the model is the keyed expression, and each of its nodes
// is keyed by its bits in every evaluation of the model. From then on the writes keep the lists and the keys.
template<typename ISetCallers, typename IListExpression, typename IIndexCall, typename ISetKeyed,
         typename IListEvaluations, typename IPickEvaluations, typename IIndexColumns>
struct dag_model_indexer {
    dag_model_indexer(ISetCallers& set_callers, IListExpression& list_expression, IIndexCall& index_call,
                      ISetKeyed& set_keyed, IListEvaluations& list_evaluations, IPickEvaluations& pick_evaluations,
                      IIndexColumns& index_columns);
    void index_model(expression& model);
private:
    ISetCallers& set_callers_;
    IListExpression& list_expression_;
    IIndexCall& index_call_;
    ISetKeyed& set_keyed_;
    IListEvaluations& list_evaluations_;
    IPickEvaluations& pick_evaluations_;
    IIndexColumns& index_columns_;
};

#define DAG_MODEL_INDEXER_TEMPLATE                                                                                   \
    template<typename ISetCallers, typename IListExpression, typename IIndexCall, typename ISetKeyed,               \
             typename IListEvaluations, typename IPickEvaluations, typename IIndexColumns>
#define DAG_MODEL_INDEXER                                                                                            \
    dag_model_indexer<ISetCallers, IListExpression, IIndexCall, ISetKeyed, IListEvaluations, IPickEvaluations,      \
                      IIndexColumns>

DAG_MODEL_INDEXER_TEMPLATE
DAG_MODEL_INDEXER::dag_model_indexer(ISetCallers& set_callers, IListExpression& list_expression,
                                     IIndexCall& index_call, ISetKeyed& set_keyed,
                                     IListEvaluations& list_evaluations, IPickEvaluations& pick_evaluations,
                                     IIndexColumns& index_columns)
    : set_callers_(set_callers)
    , list_expression_(list_expression)
    , index_call_(index_call)
    , set_keyed_(set_keyed)
    , list_evaluations_(list_evaluations)
    , pick_evaluations_(pick_evaluations)
    , index_columns_(index_columns) {}

DAG_MODEL_INDEXER_TEMPLATE
void DAG_MODEL_INDEXER::index_model(expression& model) {
    set_callers_.set_callers(&model, 1, nullptr);
    list_expression_.list_expression(model);
    std::vector<node_id> ids;
    ids.reserve(model.nodes.size());
    for (const auto& [id, found] : model.nodes) {
        index_call_.index_call(model, id);
        ids.push_back(id);
    }
    set_keyed_.set_keyed(&model);
    index_columns_.index_columns(model, ids,
                                 pick_evaluations_.pick_evaluations(list_evaluations_.list_evaluations(&model)));
}

#undef DAG_MODEL_INDEXER_TEMPLATE
#undef DAG_MODEL_INDEXER

#endif
