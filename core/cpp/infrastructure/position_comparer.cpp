#include "infrastructure/position_comparer.hpp"

bool position_comparer::operator()(const std::shared_ptr<const position>& left,
                                   const std::shared_ptr<const position>& right) const {
    if (right == nullptr) return false;
    if (left == nullptr) return true;
    return *left < *right;
}
