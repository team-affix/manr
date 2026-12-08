#ifndef LIST_MAP_CALLABLE_HPP
#define LIST_MAP_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/integer_list.hpp"

// The callable of `map`: a function applied to each of a list's integers, in order. Each application is its own
// call, so the function's body is a context whose rows are the elements.
template<typename IApplyFunction>
struct list_map_callable {
    list_map_callable(IApplyFunction& apply_function);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    IApplyFunction& apply_function_;
};

#define LIST_MAP_CALLABLE_TEMPLATE template<typename IApplyFunction>
#define LIST_MAP_CALLABLE list_map_callable<IApplyFunction>

LIST_MAP_CALLABLE_TEMPLATE
LIST_MAP_CALLABLE::list_map_callable(IApplyFunction& apply_function)
    : apply_function_(apply_function) {}

LIST_MAP_CALLABLE_TEMPLATE
std::any LIST_MAP_CALLABLE::operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const {
    const function_value& applied = std::any_cast<const function_value&>(arguments[0]);
    integer_list mapped;
    for (const integer& element : std::any_cast<const integer_list&>(arguments[1]))
        mapped.push_back(std::any_cast<integer>(
            apply_function_.apply_function(applied, owner, remaining_steps, {std::any(element)})));
    return std::any(std::move(mapped));
}

#undef LIST_MAP_CALLABLE_TEMPLATE
#undef LIST_MAP_CALLABLE

#endif
