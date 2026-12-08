#ifndef LOOP_ITERATE_CALLABLE_HPP
#define LOOP_ITERATE_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/integer.hpp"

// The callable of `iterate`: a counted loop. iterate(count, step, state) applies the step to the state count times
// (none when the count is not positive) and returns it. Generic over the state's type; the definition's type fixes
// it.
template<typename IApplyFunction>
struct loop_iterate_callable {
    loop_iterate_callable(IApplyFunction& apply_function);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    IApplyFunction& apply_function_;
};

#define LOOP_ITERATE_CALLABLE_TEMPLATE template<typename IApplyFunction>
#define LOOP_ITERATE_CALLABLE loop_iterate_callable<IApplyFunction>

LOOP_ITERATE_CALLABLE_TEMPLATE
LOOP_ITERATE_CALLABLE::loop_iterate_callable(IApplyFunction& apply_function)
    : apply_function_(apply_function) {}

LOOP_ITERATE_CALLABLE_TEMPLATE
std::any LOOP_ITERATE_CALLABLE::operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const {
    const integer& count = std::any_cast<const integer&>(arguments[0]);
    const function_value& step = std::any_cast<const function_value&>(arguments[1]);
    std::any state = arguments[2];
    for (integer done = 0; done < count; ++done)
        state = apply_function_.apply_function(step, owner, remaining_steps, {state});
    return state;
}

#undef LOOP_ITERATE_CALLABLE_TEMPLATE
#undef LOOP_ITERATE_CALLABLE

#endif
