#include "infrastructure/example_fitter.hpp"


std::optional<record> example_fitter::fit_example(const function_definition& fitted, const example& seen,
                                                  size_t& remaining_steps) const {
    record call{.output = false, .steps = 0, .evaluations = {}};
    try {
        call.output = fitted.callable(call, remaining_steps, seen.inputs);
    } catch (const evaluation_failure&) {
        return std::nullopt;
    }
    if (call.output != seen.output) return std::nullopt;
    return call;
}
