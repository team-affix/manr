#include "infrastructure/list_append_callable.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"

std::any list_append_callable::operator()(record&, size_t&, const std::any* arguments) const {
    integer_list joined = std::any_cast<const integer_list&>(arguments[0]);
    const integer_list& rest = std::any_cast<const integer_list&>(arguments[1]);
    joined.insert(joined.end(), rest.begin(), rest.end());
    return std::any(std::move(joined));
}
