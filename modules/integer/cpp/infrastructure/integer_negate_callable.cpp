#include "infrastructure/integer_negate_callable.hpp"

#include "value_objects/integer.hpp"

std::any integer_negate_callable::operator()(record&, size_t&, const std::any* arguments) const {
    return std::any(integer(-std::any_cast<const integer&>(arguments[0])));
}
