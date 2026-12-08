#include "infrastructure/integer_pair_comparer.hpp"

#include "value_objects/integer_pair.hpp"

bool integer_pair_comparer::operator()(const std::any& left, const std::any& right) const {
    return std::any_cast<const integer_pair&>(left) == std::any_cast<const integer_pair&>(right);
}
