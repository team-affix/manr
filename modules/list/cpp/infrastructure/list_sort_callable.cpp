#include "infrastructure/list_sort_callable.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"

std::any list_sort_callable::operator()(record&, size_t&, const std::any* arguments) const {
    integer_list sorted = std::any_cast<const integer_list&>(arguments[0]);
    std::sort(sorted.begin(), sorted.end());
    return std::any(std::move(sorted));
}
