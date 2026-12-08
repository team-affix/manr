#include "infrastructure/integer_multiply_callable.hpp"

#include "value_objects/evaluation_failure.hpp"
#include "value_objects/integer.hpp"

std::any integer_multiply_callable::operator()(record&, size_t&, const std::any* arguments) const {
    const integer& left = std::any_cast<const integer&>(arguments[0]);
    const integer& right = std::any_cast<const integer&>(arguments[1]);
    const bool zero = left == 0 || right == 0;
    if (zero) return std::any(integer(0));
    const bool too_large = boost::multiprecision::msb(abs(left)) + boost::multiprecision::msb(abs(right)) >=
                           k_integer_max_product_bits;
    if (too_large) throw evaluation_failure{.reason = evaluation_failure::reason_t::size_limit_exceeded};
    return std::any(integer(left * right));
}
