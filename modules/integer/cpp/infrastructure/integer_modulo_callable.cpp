#include "infrastructure/integer_modulo_callable.hpp"

#include "value_objects/integer.hpp"

std::any integer_modulo_callable::operator()(record&, size_t&, const std::any* arguments) const {
    const integer& dividend = std::any_cast<const integer&>(arguments[0]);
    const integer& divisor = std::any_cast<const integer&>(arguments[1]);
    return std::any(divisor == 0 ? dividend : integer(dividend % divisor));
}
