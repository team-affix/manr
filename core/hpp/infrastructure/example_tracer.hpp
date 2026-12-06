#ifndef EXAMPLE_TRACER_HPP
#define EXAMPLE_TRACER_HPP

#include <any>
#include <cstddef>
#include <optional>
#include <variant>
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/record.hpp"

// Calls a definition on an example's inputs, under a step counter, and returns the finished record of that call: its
// output, the steps it took, the invocations it made. Returns nothing, and leaves nothing behind, if the output is
// not the example's or the call was abandoned. The counter keeps what was spent either way.
template<typename ICompareValues>
struct example_tracer {
    example_tracer(ICompareValues& compare_values);
    std::optional<record> try_trace(const function_definition& traced, const example& seen, size_t& remaining_steps);
private:
    ICompareValues& compare_values_;
};

#define EXAMPLE_TRACER_TEMPLATE template<typename ICompareValues>
#define EXAMPLE_TRACER example_tracer<ICompareValues>

EXAMPLE_TRACER_TEMPLATE
EXAMPLE_TRACER::example_tracer(ICompareValues& compare_values)
    : compare_values_(compare_values) {}

EXAMPLE_TRACER_TEMPLATE
std::optional<record> EXAMPLE_TRACER::try_trace(const function_definition& traced, const example& seen,
                                                size_t& remaining_steps) {
    record call_record{.output = {}, .steps = 0, .subcalls = {}};
    const size_t steps_before = remaining_steps;
    try {
        call_record.output = traced.callable(call_record, remaining_steps, seen.inputs.data());
    } catch (const evaluation_failure&) {
        return std::nullopt;
    }
    call_record.steps = steps_before - remaining_steps;

    const type* const return_type = std::get<function_signature>(traced.function_type->content).return_type;
    if (!compare_values_.compare_values(return_type, call_record.output, seen.output)) return std::nullopt;
    return call_record;
}

#undef EXAMPLE_TRACER_TEMPLATE
#undef EXAMPLE_TRACER

#endif
