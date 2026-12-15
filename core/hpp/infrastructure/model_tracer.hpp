#ifndef MODEL_TRACER_HPP
#define MODEL_TRACER_HPP

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/sample.hpp"

// The steps one sample may spend, unless the caller says otherwise.
inline constexpr size_t k_core_default_budget = 100000;

// Runs a model, an expression's definition, on a data set: each sample under its own budget. If every sample gives
// its outputs within its budget, the budget, the records of the model's calls and the steps each took become the
// trace. Otherwise nothing is kept.
template<typename IFitSample, typename ISetBudget, typename ISetRecords>
struct model_tracer {
    model_tracer(IFitSample& fit_sample, ISetBudget& set_budget, ISetRecords& set_records);
    bool trace_model(const function_definition& model, const std::vector<sample>& samples,
                     size_t budget = k_core_default_budget);
private:
    IFitSample& fit_sample_;
    ISetBudget& set_budget_;
    ISetRecords& set_records_;
};

#define MODEL_TRACER_TEMPLATE template<typename IFitSample, typename ISetBudget, typename ISetRecords>
#define MODEL_TRACER model_tracer<IFitSample, ISetBudget, ISetRecords>

MODEL_TRACER_TEMPLATE
MODEL_TRACER::model_tracer(IFitSample& fit_sample, ISetBudget& set_budget, ISetRecords& set_records)
    : fit_sample_(fit_sample)
    , set_budget_(set_budget)
    , set_records_(set_records) {}

MODEL_TRACER_TEMPLATE
bool MODEL_TRACER::trace_model(const function_definition& model, const std::vector<sample>& samples,
                               size_t budget) {
    std::vector<record> calls;
    std::vector<size_t> steps;
    for (const sample& seen : samples) {
        size_t remaining_steps = budget;
        std::optional<record> call = fit_sample_.fit_sample(model, seen, remaining_steps);
        if (!call.has_value()) return false;
        calls.push_back(std::move(call.value()));
        steps.push_back(budget - remaining_steps);
    }
    set_budget_.set_budget(budget);
    set_records_.set_records(std::move(calls), std::move(steps));
    return true;
}

#undef MODEL_TRACER_TEMPLATE
#undef MODEL_TRACER

#endif
