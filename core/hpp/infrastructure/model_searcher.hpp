#ifndef MODEL_SEARCHER_HPP
#define MODEL_SEARCHER_HPP

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"

// How often, in thousandths of the iterations, the search extracts a helper or synthesizes a cut anew instead of
// trying a random term, and simplifies after its move, unless the caller says otherwise.
inline constexpr size_t k_core_default_extraction_permille = 100;
inline constexpr size_t k_core_default_synthesis_permille = 400;
inline constexpr size_t k_core_default_simplification_permille = 250;

// Searches one model forever, as long as it is asked: each iteration makes one random move (a random term in place of
// a cut, a cut synthesized anew from what it sees, or a cut extracted into a helper), and now and then simplifies (reduces by cut replacement, then inlines
// helpers called once). The vocabulary is the primitives and the model's helpers, set before each move. Every state
// fits the data. Since some iterations skip simplifying, any run of moves can happen, so any model the moves can
// build is reached in time. Every iteration that holds a smaller model than any before records it as the best.
template<typename ISetDefinitions, typename IFindHelpers, typename IPerturbTerm, typename IPerturbSynthesis,
         typename IPerturbExtraction, typename IReduce, typename IInlineSingleCalls, typename ICountSize, typename IPrintModel,
         typename IGetBestSize, typename ISetBest, typename IDraw>
struct model_searcher {
    model_searcher(ISetDefinitions& set_definitions, IFindHelpers& find_helpers, IPerturbTerm& perturb_term,
                   IPerturbSynthesis& perturb_synthesis, IPerturbExtraction& perturb_extraction, IReduce& reduce, IInlineSingleCalls& inline_single_calls,
                   ICountSize& count_size, IPrintModel& print_model, IGetBestSize& get_best_size,
                   ISetBest& set_best, IDraw& draw,
                   std::vector<std::shared_ptr<const function_definition>> primitives,
                   size_t extraction_permille = k_core_default_extraction_permille,
                   size_t synthesis_permille = k_core_default_synthesis_permille,
                   size_t simplification_permille = k_core_default_simplification_permille);
    void search_model(const function_definition& model, size_t iterations);
private:
    void refresh_vocabulary(expression& model);
    void simplify_model(expression& model);
    void record_model(const function_definition& model);

    ISetDefinitions& set_definitions_;
    IFindHelpers& find_helpers_;
    IPerturbTerm& perturb_term_;
    IPerturbSynthesis& perturb_synthesis_;
    IPerturbExtraction& perturb_extraction_;
    IReduce& reduce_;
    IInlineSingleCalls& inline_single_calls_;
    ICountSize& count_size_;
    IPrintModel& print_model_;
    IGetBestSize& get_best_size_;
    ISetBest& set_best_;
    IDraw& draw_;
    std::vector<std::shared_ptr<const function_definition>> primitives_;
    size_t extraction_permille_;
    size_t synthesis_permille_;
    size_t simplification_permille_;
    size_t iteration_;
    bool started_;
};

#define MODEL_SEARCHER_TEMPLATE                                                                                    \
    template<typename ISetDefinitions, typename IFindHelpers, typename IPerturbTerm, typename IPerturbSynthesis,  \
             typename IPerturbExtraction, typename IReduce, typename IInlineSingleCalls, typename ICountSize, typename IPrintModel,             \
             typename IGetBestSize, typename ISetBest, typename IDraw>
#define MODEL_SEARCHER                                                                                             \
    model_searcher<ISetDefinitions, IFindHelpers, IPerturbTerm, IPerturbSynthesis, IPerturbExtraction, IReduce,   \
                   IInlineSingleCalls,                                                                            \
                   ICountSize, IPrintModel, IGetBestSize, ISetBest, IDraw>

MODEL_SEARCHER_TEMPLATE
MODEL_SEARCHER::model_searcher(ISetDefinitions& set_definitions, IFindHelpers& find_helpers,
                               IPerturbTerm& perturb_term, IPerturbSynthesis& perturb_synthesis,
                               IPerturbExtraction& perturb_extraction, IReduce& reduce,
                               IInlineSingleCalls& inline_single_calls, ICountSize& count_size,
                               IPrintModel& print_model, IGetBestSize& get_best_size, ISetBest& set_best,
                               IDraw& draw, std::vector<std::shared_ptr<const function_definition>> primitives,
                               size_t extraction_permille, size_t synthesis_permille,
                               size_t simplification_permille)
    : set_definitions_(set_definitions)
    , find_helpers_(find_helpers)
    , perturb_term_(perturb_term)
    , perturb_synthesis_(perturb_synthesis)
    , perturb_extraction_(perturb_extraction)
    , reduce_(reduce)
    , inline_single_calls_(inline_single_calls)
    , count_size_(count_size)
    , print_model_(print_model)
    , get_best_size_(get_best_size)
    , set_best_(set_best)
    , draw_(draw)
    , primitives_(std::move(primitives))
    , extraction_permille_(extraction_permille)
    , synthesis_permille_(synthesis_permille)
    , simplification_permille_(simplification_permille)
    , iteration_(0)
    , started_(false) {}

MODEL_SEARCHER_TEMPLATE
void MODEL_SEARCHER::search_model(const function_definition& model, size_t iterations) {
    expression& searched = *model.expression;
    if (!started_) {
        started_ = true;
        simplify_model(searched);
        record_model(model);
    }
    for (size_t done = 0; done < iterations; ++done) {
        ++iteration_;
        refresh_vocabulary(searched);
        const size_t move = draw_.draw(1000);
        const bool extracting = move < extraction_permille_;
        const bool synthesizing = !extracting && move < extraction_permille_ + synthesis_permille_;
        if (extracting) perturb_extraction_.perturb_extraction(searched);
        else if (synthesizing) perturb_synthesis_.perturb_synthesis(searched);
        else perturb_term_.perturb_term(searched);
        const bool simplifying = draw_.draw(1000) < simplification_permille_;
        if (simplifying) simplify_model(searched);
        record_model(model);
    }
}

// Sets the vocabulary to the primitives and the helpers the model has now.
MODEL_SEARCHER_TEMPLATE
void MODEL_SEARCHER::refresh_vocabulary(expression& model) {
    std::vector<std::shared_ptr<const function_definition>> vocabulary = primitives_;
    for (std::shared_ptr<const function_definition>& helper : find_helpers_.find_helpers(model))
        vocabulary.push_back(std::move(helper));
    set_definitions_.set_definitions(std::move(vocabulary));
}

// Reduces by cut replacement, then inlines helpers called once.
MODEL_SEARCHER_TEMPLATE
void MODEL_SEARCHER::simplify_model(expression& model) {
    refresh_vocabulary(model);
    reduce_.reduce(model);
    inline_single_calls_.inline_single_calls(model);
}

// Records the model as the best if it is smaller than any before.
MODEL_SEARCHER_TEMPLATE
void MODEL_SEARCHER::record_model(const function_definition& model) {
    const size_t size = count_size_.count_size(*model.expression);
    if (size >= get_best_size_.get_size()) return;
    set_best_.set_best(size, iteration_, print_model_.print_model(model));
}

#undef MODEL_SEARCHER_TEMPLATE
#undef MODEL_SEARCHER

#endif
