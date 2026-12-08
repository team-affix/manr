#include "infrastructure/list_head_callable.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"

std::any list_head_callable::operator()(record&, size_t&, const std::any* arguments) const {
    const integer_list& list = std::any_cast<const integer_list&>(arguments[0]);
    return std::any(list.empty() ? integer(0) : list.front());
}
