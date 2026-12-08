#include "infrastructure/integer_comparer.hpp"

#include "value_objects/integer.hpp"

bool integer_comparer::operator()(const std::any& left, const std::any& right) const {
    return std::any_cast<const integer&>(left) == std::any_cast<const integer&>(right);
}
