#include "infrastructure/tree_splitter.hpp"

#include "value_objects/integer_tree.hpp"

std::optional<recursion_value_split> tree_splitter::split_value(const std::any& split) const {
    const integer_tree& tree = std::any_cast<const integer_tree&>(split);
    if (tree.node == nullptr) return std::nullopt;
    return recursion_value_split{.fields = {std::any(tree.node->value)},
                       .children = {std::any(tree.node->left), std::any(tree.node->right)}};
}
