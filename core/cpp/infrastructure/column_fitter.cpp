#include "infrastructure/column_fitter.hpp"
#include "value_objects/evaluation_failure.hpp"

std::optional<record> column_fitter::fit_columns(const function_definition& fitted, const example_columns& seen,
                                                 size_t& remaining_steps) const {
    record call{.outputs = {}, .steps = 0, .evaluations = {}};
    try {
        call.outputs = fitted.callable(call, remaining_steps, seen.inputs);
    } catch (const evaluation_failure&) {
        return std::nullopt;
    }
    if (call.outputs != seen.output) return std::nullopt;
    return call;
}
