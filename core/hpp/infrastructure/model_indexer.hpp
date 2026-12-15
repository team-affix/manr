#ifndef MODEL_INDEXER_HPP
#define MODEL_INDEXER_HPP

#include "value_objects/expression.hpp"

// Lists what a model reaches, once, before any write: the model counts as reached by one caller (with no definition,
// so it is no helper), then every node of it is indexed, and through its calls every helper it reaches. From then on
// the writes keep the list.
template<typename ISetCallers, typename IIndexNode>
struct model_indexer {
    model_indexer(ISetCallers& set_callers, IIndexNode& index_node);
    void index_model(expression& model);
private:
    ISetCallers& set_callers_;
    IIndexNode& index_node_;
};

#define MODEL_INDEXER_TEMPLATE template<typename ISetCallers, typename IIndexNode>
#define MODEL_INDEXER model_indexer<ISetCallers, IIndexNode>

MODEL_INDEXER_TEMPLATE
MODEL_INDEXER::model_indexer(ISetCallers& set_callers, IIndexNode& index_node)
    : set_callers_(set_callers)
    , index_node_(index_node) {}

MODEL_INDEXER_TEMPLATE
void MODEL_INDEXER::index_model(expression& model) {
    set_callers_.set_callers(&model, 1, nullptr);
    for (const auto& [id, found] : model.nodes)
        index_node_.index_node(model, id);
}

#undef MODEL_INDEXER_TEMPLATE
#undef MODEL_INDEXER

#endif
