#ifndef DAG_MODEL_SEARCHER_HPP
#define DAG_MODEL_SEARCHER_HPP

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "infrastructure/model_searcher.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"

// How often, in thousandths of the iterations, the search of shared syntax merges two nodes that compute the same
// bits instead of replacing a cut, unless the caller says otherwise.
inline constexpr size_t k_core_default_merge_permille = 50;

// Searches one model of shared syntax forever, as long as it is asked: each iteration makes one random move, nothing
// greedy. Most replace a random cut by a candidate synthesized from the rows it sees, chosen at random with smaller
// ones likelier; now and then one applies a law instead (inlining among them), a growing one less often than one that
// never grows; now and then one is a helper move, creating a helper two places share or reusing one the model has; and
// now and then one merges two nodes that compute the same bits. The vocabulary is the primitives and the model's
// helpers, set before each move. Every state fits the data. The leaning towards smaller models is all in the chances,
// so any run of moves can happen. Every iteration that holds a smaller model than any before records it as the best.
// The first iteration lists what the model reaches; the writes keep that list, so the helpers and the size are read
// from it, never by walking the model.
template<typename IIndexModel, typename ISetDefinitions, typename IGetHelpers, typename IPerturbSynthesis,
         typename IPerturbLaw, typename IPerturbHelpers, typename IPerturbMerge, typename IGetNodeCount,
         typename IPrintModel, typename IGetBestSize, typename ISetBest, typename IDraw>
struct dag_model_searcher {
    dag_model_searcher(IIndexModel& index_model, ISetDefinitions& set_definitions, IGetHelpers& get_helpers,
                       IPerturbSynthesis& perturb_synthesis, IPerturbLaw& perturb_law,
                       IPerturbHelpers& perturb_helpers, IPerturbMerge& perturb_merge, IGetNodeCount& get_node_count,
                       IPrintModel& print_model, IGetBestSize& get_best_size, ISetBest& set_best, IDraw& draw,
                       std::vector<std::shared_ptr<const function_definition>> primitives,
                       size_t law_permille = k_core_default_law_permille,
                       size_t helper_permille = k_core_default_helper_permille,
                       size_t merge_permille = k_core_default_merge_permille);
    void search_model(const function_definition& model, size_t iterations);
private:
    void refresh_vocabulary();
    void record_model(const function_definition& model);

    IIndexModel& index_model_;
    ISetDefinitions& set_definitions_;
    IGetHelpers& get_helpers_;
    IPerturbSynthesis& perturb_synthesis_;
    IPerturbLaw& perturb_law_;
    IPerturbHelpers& perturb_helpers_;
    IPerturbMerge& perturb_merge_;
    IGetNodeCount& get_node_count_;
    IPrintModel& print_model_;
    IGetBestSize& get_best_size_;
    ISetBest& set_best_;
    IDraw& draw_;
    std::vector<std::shared_ptr<const function_definition>> primitives_;
    size_t law_permille_;
    size_t helper_permille_;
    size_t merge_permille_;
    bool started_;
    size_t iteration_;
};

#define DAG_MODEL_SEARCHER_TEMPLATE                                                                                  \
    template<typename IIndexModel, typename ISetDefinitions, typename IGetHelpers, typename IPerturbSynthesis,       \
             typename IPerturbLaw, typename IPerturbHelpers, typename IPerturbMerge, typename IGetNodeCount,         \
             typename IPrintModel, typename IGetBestSize, typename ISetBest, typename IDraw>
#define DAG_MODEL_SEARCHER                                                                                           \
    dag_model_searcher<IIndexModel, ISetDefinitions, IGetHelpers, IPerturbSynthesis, IPerturbLaw, IPerturbHelpers,   \
                       IPerturbMerge, IGetNodeCount, IPrintModel, IGetBestSize, ISetBest, IDraw>

DAG_MODEL_SEARCHER_TEMPLATE
DAG_MODEL_SEARCHER::dag_model_searcher(IIndexModel& index_model, ISetDefinitions& set_definitions,
                                       IGetHelpers& get_helpers, IPerturbSynthesis& perturb_synthesis,
                                       IPerturbLaw& perturb_law, IPerturbHelpers& perturb_helpers,
                                       IPerturbMerge& perturb_merge, IGetNodeCount& get_node_count,
                                       IPrintModel& print_model, IGetBestSize& get_best_size, ISetBest& set_best,
                                       IDraw& draw, std::vector<std::shared_ptr<const function_definition>> primitives,
                                       size_t law_permille, size_t helper_permille, size_t merge_permille)
    : index_model_(index_model)
    , set_definitions_(set_definitions)
    , get_helpers_(get_helpers)
    , perturb_synthesis_(perturb_synthesis)
    , perturb_law_(perturb_law)
    , perturb_helpers_(perturb_helpers)
    , perturb_merge_(perturb_merge)
    , get_node_count_(get_node_count)
    , print_model_(print_model)
    , get_best_size_(get_best_size)
    , set_best_(set_best)
    , draw_(draw)
    , primitives_(std::move(primitives))
    , law_permille_(law_permille)
    , helper_permille_(helper_permille)
    , merge_permille_(merge_permille)
    , started_(false)
    , iteration_(0) {}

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
        const size_t drawn = draw_.draw(1000);
        const bool applying_law = drawn < law_permille_;
        const bool moving_helpers = !applying_law && drawn < law_permille_ + helper_permille_;
        const bool merging =
            !applying_law && !moving_helpers && drawn < law_permille_ + helper_permille_ + merge_permille_;
        if (applying_law) perturb_law_.perturb_law(searched);
        else if (moving_helpers) perturb_helpers_.perturb_helpers(searched);
        else if (merging) perturb_merge_.perturb_merge(searched);
        else perturb_synthesis_.perturb_synthesis(searched);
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
