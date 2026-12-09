#ifndef INTEGER_DIGITS_CALLABLE_HPP
#define INTEGER_DIGITS_CALLABLE_HPP

#include <any>
#include <cstddef>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/integer.hpp"

// The callable of a fold over a number's digits in a base: zero or less gives the base value; a positive n gives
// step(n mod b, fold(n div b)), so the step meets the digits from the most significant to the last. The step's
// result may be of any type, so one callable serves every result type.
template<typename IApplyFunction>
struct integer_digits_callable {
    integer_digits_callable(IApplyFunction& apply_function, integer base);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    IApplyFunction& apply_function_;
    integer base_;
};

#define INTEGER_DIGITS_CALLABLE_TEMPLATE template<typename IApplyFunction>
#define INTEGER_DIGITS_CALLABLE integer_digits_callable<IApplyFunction>

INTEGER_DIGITS_CALLABLE_TEMPLATE
INTEGER_DIGITS_CALLABLE::integer_digits_callable(IApplyFunction& apply_function, integer base)
    : apply_function_(apply_function)
    , base_(std::move(base)) {}

INTEGER_DIGITS_CALLABLE_TEMPLATE
std::any INTEGER_DIGITS_CALLABLE::operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const {
    const function_value& step = std::any_cast<const function_value&>(arguments[0]);
    std::vector<integer> digits;
    for (integer rest = std::any_cast<const integer&>(arguments[2]); rest > 0; rest /= base_)
        digits.push_back(rest % base_);
    std::any folded = arguments[1];
    for (auto digit = digits.rbegin(); digit != digits.rend(); ++digit)
        folded = apply_function_.apply_function(step, owner, remaining_steps, {std::any(*digit), folded});
    return folded;
}

#undef INTEGER_DIGITS_CALLABLE_TEMPLATE
#undef INTEGER_DIGITS_CALLABLE

#endif
