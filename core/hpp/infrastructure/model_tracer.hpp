#ifndef MODEL_TRACER_HPP
#define MODEL_TRACER_HPP

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>
#include "infrastructure/invocation.hpp"
#include "infrastructure/invocation_releaser.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/record.hpp"
#include "debug_assert.hpp"

// The steps one data row may spend, unless the caller says otherwise.
inline constexpr size_t k_core_default_step_budget = 100000;

// Runs a model, a body's definition, on a data set: each example under its own budget. If every example gives its
// output within its budget, the budget is kept, and the model's invocations are accepted and become the data rows,
// each with the steps its call took. Otherwise nothing is kept.
template<typename ITryTrace, typename IAcceptInvocation, typename ISetStepBudget, typename IInsertDataRow>
struct model_tracer {
    model_tracer(ITryTrace& try_trace, IAcceptInvocation& accept_invocation, ISetStepBudget& set_step_budget,
                 IInsertDataRow& insert_data_row);
    bool try_trace_model(const function_definition& model, const std::vector<example>& examples,
                         size_t step_budget = k_core_default_step_budget);
private:
    ITryTrace& try_trace_;
    IAcceptInvocation& accept_invocation_;
    ISetStepBudget& set_step_budget_;
    IInsertDataRow& insert_data_row_;
};

#define MODEL_TRACER_TEMPLATE \
    template<typename ITryTrace, typename IAcceptInvocation, typename ISetStepBudget, typename IInsertDataRow>
#define MODEL_TRACER model_tracer<ITryTrace, IAcceptInvocation, ISetStepBudget, IInsertDataRow>

MODEL_TRACER_TEMPLATE
MODEL_TRACER::model_tracer(ITryTrace& try_trace, IAcceptInvocation& accept_invocation,
                           ISetStepBudget& set_step_budget, IInsertDataRow& insert_data_row)
    : try_trace_(try_trace)
    , accept_invocation_(accept_invocation)
    , set_step_budget_(set_step_budget)
    , insert_data_row_(insert_data_row) {}

MODEL_TRACER_TEMPLATE
bool MODEL_TRACER::try_trace_model(const function_definition& model, const std::vector<example>& examples,
                                   size_t step_budget) {
    std::vector<record> call_records;
    for (const example& seen : examples) {
        size_t remaining_steps = step_budget;
        std::optional<record> call_record = try_trace_.try_trace(model, seen, remaining_steps);
        if (!call_record.has_value()) return false;
        DEBUG_ASSERT(call_record.value().subcalls.size() == 1);
        call_records.push_back(std::move(call_record.value()));
    }
    set_step_budget_.set_step_budget(step_budget);
    for (record& call_record : call_records) {
        std::unique_ptr<invocation, invocation_releaser>& root = call_record.subcalls.front();
        accept_invocation_.accept_invocation(*root);
        insert_data_row_.insert_data_row(std::move(root), call_record.steps);
    }
    return true;
}

#undef MODEL_TRACER_TEMPLATE
#undef MODEL_TRACER

#endif
