#ifndef MODEL_TRACER_HPP
#define MODEL_TRACER_HPP

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"

// The steps one example may spend, unless the caller says otherwise.
inline constexpr size_t k_core_default_budget = 100000;

// Runs a model, an expression's definition, on a data set: each example under its own budget. If every example gives
// its output within its budget, the budget and the records of the model's calls become the trace. Otherwise nothing
// is kept.
template<typename IFitExample, typename ISetBudget, typename ISetRecords>
struct model_tracer {
    model_tracer(IFitExample& fit_example, ISetBudget& set_budget, ISetRecords& set_records);
    bool trace_model(const function_definition& model, const std::vector<example>& examples,
                     size_t budget = k_core_default_budget);
private:
    IFitExample& fit_example_;
    ISetBudget& set_budget_;
    ISetRecords& set_records_;
};

#define MODEL_TRACER_TEMPLATE template<typename IFitExample, typename ISetBudget, typename ISetRecords>
#define MODEL_TRACER model_tracer<IFitExample, ISetBudget, ISetRecords>

MODEL_TRACER_TEMPLATE
MODEL_TRACER::model_tracer(IFitExample& fit_example, ISetBudget& set_budget, ISetRecords& set_records)
    : fit_example_(fit_example)
    , set_budget_(set_budget)
    , set_records_(set_records) {}

MODEL_TRACER_TEMPLATE
bool MODEL_TRACER::trace_model(const function_definition& model, const std::vector<example>& examples,
                               size_t budget) {
    std::vector<record> calls;
    for (const example& seen : examples) {
        size_t remaining_steps = budget;
        std::optional<record> call = fit_example_.fit_example(model, seen, remaining_steps);
        if (!call.has_value()) return false;
        calls.push_back(std::move(call.value()));
    }
    set_budget_.set_budget(budget);
    set_records_.set_records(std::move(calls));
    return true;
}

#undef MODEL_TRACER_TEMPLATE
#undef MODEL_TRACER

#endif
