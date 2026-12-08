#ifndef MODEL_SOLVER_HPP
#define MODEL_SOLVER_HPP

#include <cstddef>
#include <memory>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"

// Finds a small model of some examples: starts from the lookup piecewise over them, which reproduces them by
// construction, traces it, and reduces it by cut replacement (the fast layer). Then the complete layer: the smallest
// model an exhaustive search by size finds for the examples, within its budget, replaces the reduced one if it is
// smaller, and is traced and reduced in turn. Returns null when the examples give two outputs for one input, or the
// lookup does not run within the budget.
template<typename IDeduplicate, typename ISynthesizeLookup, typename ITraceModel, typename IReduce,
         typename ISynthesizeExhaustively, typename ICountSize>
struct model_solver {
    model_solver(IDeduplicate& deduplicate, ISynthesizeLookup& synthesize_lookup, ITraceModel& trace_model,
                 IReduce& reduce, ISynthesizeExhaustively& synthesize_exhaustively, ICountSize& count_size);
    std::shared_ptr<const function_definition> solve(const function_signature& signature,
                                                     const std::vector<example>& examples, size_t budget) const;
private:
    IDeduplicate& deduplicate_;
    ISynthesizeLookup& synthesize_lookup_;
    ITraceModel& trace_model_;
    IReduce& reduce_;
    ISynthesizeExhaustively& synthesize_exhaustively_;
    ICountSize& count_size_;
};

#define MODEL_SOLVER_TEMPLATE                                                                                       \
    template<typename IDeduplicate, typename ISynthesizeLookup, typename ITraceModel, typename IReduce,             \
             typename ISynthesizeExhaustively, typename ICountSize>
#define MODEL_SOLVER                                                                                                \
    model_solver<IDeduplicate, ISynthesizeLookup, ITraceModel, IReduce, ISynthesizeExhaustively, ICountSize>

MODEL_SOLVER_TEMPLATE
MODEL_SOLVER::model_solver(IDeduplicate& deduplicate, ISynthesizeLookup& synthesize_lookup, ITraceModel& trace_model,
                           IReduce& reduce, ISynthesizeExhaustively& synthesize_exhaustively, ICountSize& count_size)
    : deduplicate_(deduplicate)
    , synthesize_lookup_(synthesize_lookup)
    , trace_model_(trace_model)
    , reduce_(reduce)
    , synthesize_exhaustively_(synthesize_exhaustively)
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
    const std::shared_ptr<const function_definition> searched = synthesize_exhaustively_.synthesize(signature, rows);
    const bool smaller = searched != nullptr &&
                         count_size_.count_size(*searched->expression) < count_size_.count_size(*model->expression);
    if (!smaller || !trace_model_.trace_model(*searched, examples, budget)) return model;
    reduce_.reduce(*searched->expression);
    return searched;
}

#undef MODEL_SOLVER_TEMPLATE
#undef MODEL_SOLVER

#endif
