#include "infrastructure/boolean_comparer.hpp"


bool boolean_comparer::operator()(const std::any& left, const std::any& right) const {
    return std::any_cast<bool>(left) == std::any_cast<bool>(right);
}
