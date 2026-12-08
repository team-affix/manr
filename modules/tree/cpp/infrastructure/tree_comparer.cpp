#include "infrastructure/tree_comparer.hpp"

bool tree_comparer::operator()(const std::any& left, const std::any& right) const {
    return compare_trees(std::any_cast<const integer_tree&>(left), std::any_cast<const integer_tree&>(right));
}

bool tree_comparer::compare_trees(const integer_tree& left, const integer_tree& right) {
    if (left.node == right.node) return true;
    if (left.node == nullptr || right.node == nullptr) return false;
    return left.node->value == right.node->value && compare_trees(left.node->left, right.node->left) &&
           compare_trees(left.node->right, right.node->right);
}
