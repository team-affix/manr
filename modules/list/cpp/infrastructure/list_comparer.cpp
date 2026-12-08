#include "infrastructure/list_comparer.hpp"

#include "value_objects/integer_list.hpp"

bool list_comparer::operator()(const std::any& left, const std::any& right) const {
    return std::any_cast<const integer_list&>(left) == std::any_cast<const integer_list&>(right);
}
