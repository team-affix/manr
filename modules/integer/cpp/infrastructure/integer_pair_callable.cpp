#include "infrastructure/integer_pair_callable.hpp"

#include "value_objects/integer.hpp"
#include "value_objects/integer_pair.hpp"

std::any integer_pair_callable::operator()(record&, size_t&, const std::any* arguments) const {
    return std::any(integer_pair{.first = std::any_cast<const integer&>(arguments[0]),
                                 .second = std::any_cast<const integer&>(arguments[1])});
}
