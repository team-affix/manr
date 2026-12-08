#include "infrastructure/list_reverse_callable.hpp"

#include "value_objects/integer_list.hpp"

std::any list_reverse_callable::operator()(record&, size_t&, const std::any* arguments) const {
    const integer_list& reversed = std::any_cast<const integer_list&>(arguments[0]);
    return std::any(integer_list(reversed.rbegin(), reversed.rend()));
}
