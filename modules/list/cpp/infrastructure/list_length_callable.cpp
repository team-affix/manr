#include "infrastructure/list_length_callable.hpp"

#include "value_objects/integer_list.hpp"

std::any list_length_callable::operator()(record&, size_t&, const std::any* arguments) const {
    return std::any(integer(std::any_cast<const integer_list&>(arguments[0]).size()));
}
