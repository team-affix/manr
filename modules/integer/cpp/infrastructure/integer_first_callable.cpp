#include "infrastructure/integer_first_callable.hpp"

#include "value_objects/integer_pair.hpp"

std::any integer_first_callable::operator()(record&, size_t&, const std::any* arguments) const {
    return std::any(std::any_cast<const integer_pair&>(arguments[0]).first);
}
