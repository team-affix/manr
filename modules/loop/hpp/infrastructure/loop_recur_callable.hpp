#ifndef LOOP_RECUR_CALLABLE_HPP
#define LOOP_RECUR_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/integer.hpp"

// The callable of `recur`: structural recursion over a count. A count of zero or less gives the base; a count n gives
// step(n, recur(n − 1)), so step(n, ... step(2, step(1, base))). The step's result may be of any type, so one callable
// serves every result type.
template<typename IApplyFunction>
struct loop_recur_callable {
    loop_recur_callable(IApplyFunction& apply_function);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    IApplyFunction& apply_function_;
};

#define LOOP_RECUR_CALLABLE_TEMPLATE template<typename IApplyFunction>
#define LOOP_RECUR_CALLABLE loop_recur_callable<IApplyFunction>

LOOP_RECUR_CALLABLE_TEMPLATE
LOOP_RECUR_CALLABLE::loop_recur_callable(IApplyFunction& apply_function)
    : apply_function_(apply_function) {}

LOOP_RECUR_CALLABLE_TEMPLATE
std::any LOOP_RECUR_CALLABLE::operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const {
    const function_value& step = std::any_cast<const function_value&>(arguments[0]);
    const integer& count = std::any_cast<const integer&>(arguments[2]);
    std::any folded = arguments[1];
    for (integer counted = 1; counted <= count; ++counted)
        folded = apply_function_.apply_function(step, owner, remaining_steps, {std::any(counted), folded});
    return folded;
}

#undef LOOP_RECUR_CALLABLE_TEMPLATE
#undef LOOP_RECUR_CALLABLE

#endif
