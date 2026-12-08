#include "infrastructure/integer_max_callable.hpp"

#include <algorithm>
#include "value_objects/integer.hpp"

std::any integer_max_callable::operator()(record&, size_t&, const std::any* arguments) const {
    const integer& left = std::any_cast<const integer&>(arguments[0]);
    const integer& right = std::any_cast<const integer&>(arguments[1]);
    return std::any(integer(std::max(left, right)));
}
