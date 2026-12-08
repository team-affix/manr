#include "infrastructure/list_drop_callable.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"

std::any list_drop_callable::operator()(record&, size_t&, const std::any* arguments) const {
    const integer& count = std::any_cast<const integer&>(arguments[0]);
    const integer_list& list = std::any_cast<const integer_list&>(arguments[1]);
    const bool none = count <= 0;
    const bool all = count >= integer(list.size());
    const size_t dropped = none ? 0 : (all ? list.size() : count.convert_to<size_t>());
    return std::any(integer_list(list.begin() + static_cast<std::ptrdiff_t>(dropped), list.end()));
}
