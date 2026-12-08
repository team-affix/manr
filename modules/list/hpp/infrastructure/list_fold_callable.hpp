#ifndef LIST_FOLD_CALLABLE_HPP
#define LIST_FOLD_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/integer_list.hpp"

// The callable of `fold`: a left fold, step(... step(step(start, x1), x2) ..., xn).
template<typename IApplyFunction>
struct list_fold_callable {
    list_fold_callable(IApplyFunction& apply_function);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    IApplyFunction& apply_function_;
};

#define LIST_FOLD_CALLABLE_TEMPLATE template<typename IApplyFunction>
#define LIST_FOLD_CALLABLE list_fold_callable<IApplyFunction>

LIST_FOLD_CALLABLE_TEMPLATE
LIST_FOLD_CALLABLE::list_fold_callable(IApplyFunction& apply_function)
    : apply_function_(apply_function) {}

LIST_FOLD_CALLABLE_TEMPLATE
std::any LIST_FOLD_CALLABLE::operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const {
    const function_value& step = std::any_cast<const function_value&>(arguments[0]);
    std::any folded = arguments[1];
    for (const integer& element : std::any_cast<const integer_list&>(arguments[2]))
        folded = apply_function_.apply_function(step, owner, remaining_steps, {folded, std::any(element)});
    return folded;
}

#undef LIST_FOLD_CALLABLE_TEMPLATE
#undef LIST_FOLD_CALLABLE

#endif
