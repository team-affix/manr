#ifndef LIST_FILTER_CALLABLE_HPP
#define LIST_FILTER_CALLABLE_HPP

#include <any>
#include <cstddef>
#include <utility>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/integer_list.hpp"

// The callable of `filter`: a list's integers for which a predicate holds, in order. Each test is its own call, so the
// predicate's body is a context whose rows are the elements.
template<typename IApplyFunction>
struct list_filter_callable {
    list_filter_callable(IApplyFunction& apply_function);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    IApplyFunction& apply_function_;
};

#define LIST_FILTER_CALLABLE_TEMPLATE template<typename IApplyFunction>
#define LIST_FILTER_CALLABLE list_filter_callable<IApplyFunction>

LIST_FILTER_CALLABLE_TEMPLATE
LIST_FILTER_CALLABLE::list_filter_callable(IApplyFunction& apply_function)
    : apply_function_(apply_function) {}

LIST_FILTER_CALLABLE_TEMPLATE
std::any LIST_FILTER_CALLABLE::operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const {
    const function_value& applied = std::any_cast<const function_value&>(arguments[0]);
    integer_list kept;
    for (const integer& element : std::any_cast<const integer_list&>(arguments[1]))
        if (std::any_cast<bool>(apply_function_.apply_function(applied, owner, remaining_steps, {std::any(element)})))
            kept.push_back(element);
    return std::any(std::move(kept));
}

#undef LIST_FILTER_CALLABLE_TEMPLATE
#undef LIST_FILTER_CALLABLE

#endif
