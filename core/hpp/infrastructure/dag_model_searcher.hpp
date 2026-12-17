#ifndef DAG_MODEL_SEARCHER_HPP
#define DAG_MODEL_SEARCHER_HPP

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"

// Searches one model of shared syntax forever, as long as it is asked: each iteration replaces a random cut by a
// candidate synthesized from the rows it sees, chosen at random with smaller ones likelier, nothing greedy. The
// vocabulary is the primitives and the model's helpers, set before each move. Every state fits the data. Every
// iteration that holds a smaller model than any before records it as the best. The first iteration lists the model;
// the writes keep that list, so the helpers and the size are read from it, never by walking the model.
template<typename IIndexModel, typename ISetDefinitions, typename IGetHelpers, typename IPerturbSynthesis,
         typename IGetNodeCount, typename IPrintModel, typename IGetBestSize, typename ISetBest>
struct dag_model_searcher {
    dag_model_searcher(IIndexModel& index_model, ISetDefinitions& set_definitions, IGetHelpers& get_helpers,
                       IPerturbSynthesis& perturb_synthesis, IGetNodeCount& get_node_count,
                       IPrintModel& print_model, IGetBestSize& get_best_size, ISetBest& set_best,
                       std::vector<std::shared_ptr<const function_definition>> primitives);
    void search_model(const function_definition& model, size_t iterations);
private:
    void refresh_vocabulary();
    void record_model(const function_definition& model);
    IIndexModel& index_model_;
    ISetDefinitions& set_definitions_;
    IGetHelpers& get_helpers_;
    IPerturbSynthesis& perturb_synthesis_;
    IGetNodeCount& get_node_count_;
    IPrintModel& print_model_;
    IGetBestSize& get_best_size_;
    ISetBest& set_best_;
    std::vector<std::shared_ptr<const function_definition>> primitives_;
    size_t iteration_;
    bool started_;
};

#define DAG_MODEL_SEARCHER_TEMPLATE                                                                                  \
    template<typename IIndexModel, typename ISetDefinitions, typename IGetHelpers, typename IPerturbSynthesis,       \
             typename IGetNodeCount, typename IPrintModel, typename IGetBestSize, typename ISetBest>
#define DAG_MODEL_SEARCHER                                                                                           \
    dag_model_searcher<IIndexModel, ISetDefinitions, IGetHelpers, IPerturbSynthesis, IGetNodeCount, IPrintModel,    \
                       IGetBestSize, ISetBest>

DAG_MODEL_SEARCHER_TEMPLATE
DAG_MODEL_SEARCHER::dag_model_searcher(IIndexModel& index_model, ISetDefinitions& set_definitions,
                                       IGetHelpers& get_helpers, IPerturbSynthesis& perturb_synthesis,
                                       IGetNodeCount& get_node_count, IPrintModel& print_model,
                                       IGetBestSize& get_best_size, ISetBest& set_best,
                                       std::vector<std::shared_ptr<const function_definition>> primitives)
    : index_model_(index_model)
    , set_definitions_(set_definitions)
    , get_helpers_(get_helpers)
    , perturb_synthesis_(perturb_synthesis)
    , get_node_count_(get_node_count)
    , print_model_(print_model)
    , get_best_size_(get_best_size)
    , set_best_(set_best)
    , primitives_(std::move(primitives))
    , iteration_(0)
    , started_(false) {}

DAG_MODEL_SEARCHER_TEMPLATE
void DAG_MODEL_SEARCHER::search_model(const function_definition& model, size_t iterations) {
    expression& searched = *model.expression;
    if (!started_) {
        started_ = true;
        index_model_.index_model(searched);
        record_model(model);
    }
    for (size_t done = 0; done < iterations; ++done) {
        ++iteration_;
        refresh_vocabulary();
        perturb_synthesis_.perturb_synthesis(searched);
        record_model(model);
    }
}

// Sets the vocabulary to the primitives and the helpers the model has now.
DAG_MODEL_SEARCHER_TEMPLATE
void DAG_MODEL_SEARCHER::refresh_vocabulary() {
    std::vector<std::shared_ptr<const function_definition>> vocabulary = primitives_;
    const std::vector<std::shared_ptr<const function_definition>>& helpers = get_helpers_.get_helpers();
    vocabulary.insert(vocabulary.end(), helpers.begin(), helpers.end());
    set_definitions_.set_definitions(std::move(vocabulary));
}

// Records the model as the best if it is smaller than any before.
DAG_MODEL_SEARCHER_TEMPLATE
void DAG_MODEL_SEARCHER::record_model(const function_definition& model) {
    const size_t size = get_node_count_.get_node_count();
    if (size >= get_best_size_.get_size()) return;
    set_best_.set_best(size, iteration_, print_model_.print_model(model));
}

#undef DAG_MODEL_SEARCHER_TEMPLATE
#undef DAG_MODEL_SEARCHER

#endif
