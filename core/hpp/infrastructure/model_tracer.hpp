#ifndef MODEL_TRACER_HPP
#define MODEL_TRACER_HPP

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/sample.hpp"
#include "value_objects/sample_columns.hpp"

// The steps one sample may spend, unless the caller says otherwise.
inline constexpr size_t k_core_default_budget = 100000;

// Runs a model, an expression's definition, on a data set: every sample at once, by column, each under its own
// budget. If every sample gives its outputs within its budget, the budget, the record of the model's call and the
// steps each sample took become the trace: one trace record for all the samples, or none if there are none. Otherwise
// nothing is kept.
template<typename ITransposeSamples, typename IFitSamples, typename ISetBudget, typename ISetRecords>
struct model_tracer {
    model_tracer(ITransposeSamples& transpose_samples, IFitSamples& fit_samples, ISetBudget& set_budget,
                 ISetRecords& set_records);
    bool trace_model(const function_definition& model, const std::vector<sample>& samples,
                     size_t budget = k_core_default_budget);
private:
    ITransposeSamples& transpose_samples_;
    IFitSamples& fit_samples_;
    ISetBudget& set_budget_;
    ISetRecords& set_records_;
};

#define MODEL_TRACER_TEMPLATE                                                                                      \
    template<typename ITransposeSamples, typename IFitSamples, typename ISetBudget, typename ISetRecords>
#define MODEL_TRACER model_tracer<ITransposeSamples, IFitSamples, ISetBudget, ISetRecords>

MODEL_TRACER_TEMPLATE
MODEL_TRACER::model_tracer(ITransposeSamples& transpose_samples, IFitSamples& fit_samples, ISetBudget& set_budget,
                           ISetRecords& set_records)
    : transpose_samples_(transpose_samples)
    , fit_samples_(fit_samples)
    , set_budget_(set_budget)
    , set_records_(set_records) {}

MODEL_TRACER_TEMPLATE
bool MODEL_TRACER::trace_model(const function_definition& model, const std::vector<sample>& samples,
                               size_t budget) {
    std::vector<record> calls;
    std::vector<size_t> steps;
    if (!samples.empty()) {
        size_t remaining_steps = budget;
        std::optional<record> call =
            fit_samples_.fit_samples(model, transpose_samples_.transpose_samples(samples), remaining_steps);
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
