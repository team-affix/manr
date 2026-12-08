#ifndef LIST_FOLDR_CALLABLE_HPP
#define LIST_FOLDR_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/integer_list.hpp"

// The callable of `foldr`: structural recursion over a list. The empty list gives the base; a list gives
// step(head, foldr(tail)), so step(x1, step(x2, ... step(xn, base))). The step's result may be of any type, so one
// callable serves every result type.
template<typename IApplyFunction>
struct list_foldr_callable {
    list_foldr_callable(IApplyFunction& apply_function);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    IApplyFunction& apply_function_;
};

#define LIST_FOLDR_CALLABLE_TEMPLATE template<typename IApplyFunction>
#define LIST_FOLDR_CALLABLE list_foldr_callable<IApplyFunction>

LIST_FOLDR_CALLABLE_TEMPLATE
LIST_FOLDR_CALLABLE::list_foldr_callable(IApplyFunction& apply_function)
    : apply_function_(apply_function) {}

LIST_FOLDR_CALLABLE_TEMPLATE
std::any LIST_FOLDR_CALLABLE::operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const {
    const function_value& step = std::any_cast<const function_value&>(arguments[0]);
    const integer_list& list = std::any_cast<const integer_list&>(arguments[2]);
    std::any folded = arguments[1];
    for (auto element = list.rbegin(); element != list.rend(); ++element)
        folded = apply_function_.apply_function(step, owner, remaining_steps, {std::any(*element), folded});
    return folded;
}

#undef LIST_FOLDR_CALLABLE_TEMPLATE
#undef LIST_FOLDR_CALLABLE

#endif
