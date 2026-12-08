#include "infrastructure/text_comparer.hpp"

#include <string>

bool text_comparer::operator()(const std::any& left, const std::any& right) const {
    return std::any_cast<const std::string&>(left) == std::any_cast<const std::string&>(right);
}
