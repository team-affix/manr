#ifndef EXAMPLE_FITTER_HPP
#define EXAMPLE_FITTER_HPP

#include <cstddef>
#include <optional>
#include <variant>
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/type.hpp"

// Calls a definition on an example's inputs, under a step counter, and returns the record of that call: its output,
// its step, the evaluations it made. Returns nothing, and leaves nothing behind, if the output is not the example's
// or the call was abandoned. The counter keeps what was spent either way.
template<typename ICompareValues>
struct example_fitter {
    example_fitter(ICompareValues& compare_values);
    std::optional<record> fit_example(const function_definition& fitted, const example& seen,
                                      size_t& remaining_steps) const;
private:
    ICompareValues& compare_values_;
};

#define EXAMPLE_FITTER_TEMPLATE template<typename ICompareValues>
#define EXAMPLE_FITTER example_fitter<ICompareValues>

EXAMPLE_FITTER_TEMPLATE
EXAMPLE_FITTER::example_fitter(ICompareValues& compare_values)
    : compare_values_(compare_values) {}

EXAMPLE_FITTER_TEMPLATE
std::optional<record> EXAMPLE_FITTER::fit_example(const function_definition& fitted, const example& seen,
                                                  size_t& remaining_steps) const {
    record call{.output = {}, .steps = 0, .evaluations = {}};
    try {
        call.output = fitted.callable(call, remaining_steps, seen.inputs.data());
    } catch (const evaluation_failure&) {
        return std::nullopt;
    }
    const type* const return_type = std::get<function_signature>(fitted.function_type->content).return_type;
    if (!compare_values_.compare_values(return_type, call.output, seen.output)) return std::nullopt;
    return call;
}

#undef EXAMPLE_FITTER_TEMPLATE
#undef EXAMPLE_FITTER

#endif
