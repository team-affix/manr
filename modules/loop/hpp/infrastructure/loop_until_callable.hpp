#ifndef LOOP_UNTIL_CALLABLE_HPP
#define LOOP_UNTIL_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_value.hpp"

// The callable of `until`: a while loop. Steps the state until the test holds of it, and returns it: until(done,
// step, state) is state if done(state), else until(done, step, step(state)). Every call charges a step, so a loop that
// never ends runs out of steps and fails. Generic over the state's type; the definition's type fixes it.
template<typename IApplyFunction>
struct loop_until_callable {
    loop_until_callable(IApplyFunction& apply_function);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    IApplyFunction& apply_function_;
};

#define LOOP_UNTIL_CALLABLE_TEMPLATE template<typename IApplyFunction>
#define LOOP_UNTIL_CALLABLE loop_until_callable<IApplyFunction>

LOOP_UNTIL_CALLABLE_TEMPLATE
LOOP_UNTIL_CALLABLE::loop_until_callable(IApplyFunction& apply_function)
    : apply_function_(apply_function) {}

LOOP_UNTIL_CALLABLE_TEMPLATE
std::any LOOP_UNTIL_CALLABLE::operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const {
    const function_value& done = std::any_cast<const function_value&>(arguments[0]);
    const function_value& step = std::any_cast<const function_value&>(arguments[1]);
    std::any state = arguments[2];
    while (!std::any_cast<bool>(apply_function_.apply_function(done, owner, remaining_steps, {state})))
        state = apply_function_.apply_function(step, owner, remaining_steps, {state});
    return state;
}

#undef LOOP_UNTIL_CALLABLE_TEMPLATE
#undef LOOP_UNTIL_CALLABLE

#endif
