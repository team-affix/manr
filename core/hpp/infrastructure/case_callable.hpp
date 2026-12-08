#ifndef CASE_CALLABLE_HPP
#define CASE_CALLABLE_HPP

#include <any>
#include <cstddef>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/type.hpp"

// The callable of `case`: its arguments are a subject, `key_count` pairs of a key and an arm, a default arm, then
// the `argument_count` arguments every arm takes. The arm of the first key equal to the subject is applied to those
// arguments, or the default arm if none is: only the chosen arm runs, so each arm is its own context and sees only
// the rows routed to it.
template<typename ICompareValues, typename IApplyFunction>
struct case_callable {
    case_callable(ICompareValues& compare_values, IApplyFunction& apply_function, const type* key_type,
                  size_t key_count, size_t argument_count);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    ICompareValues& compare_values_;
    IApplyFunction& apply_function_;
    const type* key_type_;
    size_t key_count_;
    size_t argument_count_;
};

#define CASE_CALLABLE_TEMPLATE template<typename ICompareValues, typename IApplyFunction>
#define CASE_CALLABLE case_callable<ICompareValues, IApplyFunction>

CASE_CALLABLE_TEMPLATE
CASE_CALLABLE::case_callable(ICompareValues& compare_values, IApplyFunction& apply_function, const type* key_type,
                             size_t key_count, size_t argument_count)
    : compare_values_(compare_values)
    , apply_function_(apply_function)
    , key_type_(key_type)
    , key_count_(key_count)
    , argument_count_(argument_count) {}

CASE_CALLABLE_TEMPLATE
std::any CASE_CALLABLE::operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const {
    size_t arm = 2 + 2 * key_count_ - 1;
    for (size_t index = 0; index < key_count_; ++index) {
        if (!compare_values_.compare_values(key_type_, arguments[0], arguments[1 + 2 * index])) continue;
        arm = 2 + 2 * index;
        break;
    }
    const size_t first_argument = 2 + 2 * key_count_;
    const std::vector<std::any> passed(arguments + first_argument, arguments + first_argument + argument_count_);
    return apply_function_.apply_function(std::any_cast<const function_value&>(arguments[arm]), owner,
                                          remaining_steps, passed);
}

#undef CASE_CALLABLE_TEMPLATE
#undef CASE_CALLABLE

#endif
