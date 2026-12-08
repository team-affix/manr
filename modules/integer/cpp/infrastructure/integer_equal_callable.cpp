#include "infrastructure/integer_equal_callable.hpp"

#include "value_objects/integer.hpp"

std::any integer_equal_callable::operator()(record&, size_t&, const std::any* arguments) const {
    return std::any(std::any_cast<const integer&>(arguments[0]) == std::any_cast<const integer&>(arguments[1]));
}
