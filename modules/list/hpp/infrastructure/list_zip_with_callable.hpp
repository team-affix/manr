#ifndef LIST_ZIP_WITH_CALLABLE_HPP
#define LIST_ZIP_WITH_CALLABLE_HPP

#include <any>
#include <cstddef>
#include <utility>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/integer_list.hpp"

// The callable of `zip_with`: a function applied to the integers of two lists in the same place, as far as the
// shorter list goes. Each application is its own call, so the function's body is a context whose rows are the pairs.
template<typename IApplyFunction>
struct list_zip_with_callable {
    list_zip_with_callable(IApplyFunction& apply_function);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    IApplyFunction& apply_function_;
};

#define LIST_ZIP_WITH_CALLABLE_TEMPLATE template<typename IApplyFunction>
#define LIST_ZIP_WITH_CALLABLE list_zip_with_callable<IApplyFunction>

LIST_ZIP_WITH_CALLABLE_TEMPLATE
LIST_ZIP_WITH_CALLABLE::list_zip_with_callable(IApplyFunction& apply_function)
    : apply_function_(apply_function) {}

LIST_ZIP_WITH_CALLABLE_TEMPLATE
std::any LIST_ZIP_WITH_CALLABLE::operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const {
    const function_value& applied = std::any_cast<const function_value&>(arguments[0]);
    const integer_list& left = std::any_cast<const integer_list&>(arguments[1]);
    const integer_list& right = std::any_cast<const integer_list&>(arguments[2]);
    integer_list zipped;
    for (size_t index = 0; index < left.size() && index < right.size(); ++index)
        zipped.push_back(std::any_cast<integer>(apply_function_.apply_function(
            applied, owner, remaining_steps, {std::any(left[index]), std::any(right[index])})));
    return std::any(std::move(zipped));
}

#undef LIST_ZIP_WITH_CALLABLE_TEMPLATE
#undef LIST_ZIP_WITH_CALLABLE

#endif
