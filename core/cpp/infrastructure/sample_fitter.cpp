#include "infrastructure/sample_fitter.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/expression.hpp"
#include "debug_assert.hpp"


std::optional<record> sample_fitter::fit_sample(const function_definition& model, const sample& seen,
                                                size_t& remaining_steps) const {
    DEBUG_ASSERT(model.expression != nullptr);
    DEBUG_ASSERT(model.expression->roots.size() == seen.outputs.size());
    record call{.output = false, .steps = 0, .evaluations = {}};
    try {
        call.output = model.callable(call, remaining_steps, seen.inputs);
    } catch (const evaluation_failure&) {
        return std::nullopt;
    }
    const evaluation& made = *call.evaluations.back();
    for (size_t index = 0; index < seen.outputs.size(); ++index)
        if (made.records.at(model.expression->roots[index]).output != seen.outputs[index]) return std::nullopt;
    return call;
}
