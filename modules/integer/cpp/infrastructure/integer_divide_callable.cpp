#include "infrastructure/integer_divide_callable.hpp"

#include "value_objects/integer.hpp"

std::any integer_divide_callable::operator()(record&, size_t&, const std::any* arguments) const {
    const integer& dividend = std::any_cast<const integer&>(arguments[0]);
    const integer& divisor = std::any_cast<const integer&>(arguments[1]);
    return std::any(divisor == 0 ? integer(0) : integer(dividend / divisor));
}
