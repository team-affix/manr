#include "infrastructure/list_cons_callable.hpp"

#include <utility>
#include "value_objects/integer_list.hpp"

std::any list_cons_callable::operator()(record&, size_t&, const std::any* arguments) const {
    integer_list made{std::any_cast<const integer&>(arguments[0])};
    const integer_list& rest = std::any_cast<const integer_list&>(arguments[1]);
    made.insert(made.end(), rest.begin(), rest.end());
    return std::any(std::move(made));
}
