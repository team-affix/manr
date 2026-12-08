#ifndef MODEL_SOLVER_HPP
#define MODEL_SOLVER_HPP

#include <cstddef>
#include <memory>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"

// Finds a small model of some examples: starts from the lookup piecewise over them, which reproduces them by
// construction, traces it, and reduces it by cut replacement (the fast layer). Then the complete layer: exhaustive
// searches by size, each within its budget, propose models of the examples; the smallest replaces the reduced model
// if it is smaller, and is traced and reduced in turn. Returns null when the examples give two outputs for one input,
// or the lookup does not run within the budget.
template<typename IDeduplicate, typename ISynthesizeLookup, typename ITraceModel, typename IReduce,
         typename ICollectSearched, typename ICountSize>
struct model_solver {
    model_solver(IDeduplicate& deduplicate, ISynthesizeLookup& synthesize_lookup, ITraceModel& trace_model,
                 IReduce& reduce, ICollectSearched& collect_searched, ICountSize& count_size);
    std::shared_ptr<const function_definition> solve(const function_signature& signature,
                                                     const std::vector<example>& examples, size_t budget) const;
private:
    IDeduplicate& deduplicate_;
    ISynthesizeLookup& synthesize_lookup_;
    ITraceModel& trace_model_;
    IReduce& reduce_;
    ICollectSearched& collect_searched_;
    ICountSize& count_size_;
};

#define MODEL_SOLVER_TEMPLATE                                                                                       \
    template<typename IDeduplicate, typename ISynthesizeLookup, typename ITraceModel, typename IReduce,             \
             typename ICollectSearched, typename ICountSize>
#define MODEL_SOLVER                                                                                                \
    model_solver<IDeduplicate, ISynthesizeLookup, ITraceModel, IReduce, ICollectSearched, ICountSize>

MODEL_SOLVER_TEMPLATE
MODEL_SOLVER::model_solver(IDeduplicate& deduplicate, ISynthesizeLookup& synthesize_lookup, ITraceModel& trace_model,
                           IReduce& reduce, ICollectSearched& collect_searched, ICountSize& count_size)
    : deduplicate_(deduplicate)
    , synthesize_lookup_(synthesize_lookup)
    , trace_model_(trace_model)
    , reduce_(reduce)
    , collect_searched_(collect_searched)
    , count_size_(count_size) {}

MODEL_SOLVER_TEMPLATE
std::shared_ptr<const function_definition> MODEL_SOLVER::solve(const function_signature& signature,
                                                               const std::vector<example>& examples,
                                                               size_t budget) const {
    const std::vector<example> rows = deduplicate_.deduplicate(signature, examples);
    const std::shared_ptr<const function_definition> model = synthesize_lookup_.synthesize(signature, rows);
    if (model == nullptr) return nullptr;
    if (!trace_model_.trace_model(*model, examples, budget)) return nullptr;
    reduce_.reduce(*model->expression);
    std::shared_ptr<const function_definition> searched;
    size_t smallest = count_size_.count_size(*model->expression);
    for (const std::shared_ptr<const function_definition>& found :
         collect_searched_.collect_candidates(signature, rows)) {
        const size_t size = count_size_.count_size(*found->expression);
        if (size >= smallest) continue;
        searched = found;
        smallest = size;
    }
    if (searched == nullptr || !trace_model_.trace_model(*searched, examples, budget)) return model;
    reduce_.reduce(*searched->expression);
    return searched;
}

#undef MODEL_SOLVER_TEMPLATE
#undef MODEL_SOLVER

#endif
