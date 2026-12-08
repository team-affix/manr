#include "infrastructure/list_tail_callable.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"

std::any list_tail_callable::operator()(record&, size_t&, const std::any* arguments) const {
    const integer_list& list = std::any_cast<const integer_list&>(arguments[0]);
    if (list.empty()) return std::any(integer_list{});
    return std::any(integer_list(list.begin() + 1, list.end()));
}
