#include "infrastructure/tree_value_callable.hpp"

#include "value_objects/integer.hpp"
#include "value_objects/integer_tree.hpp"

std::any tree_value_callable::operator()(record&, size_t&, const std::any* arguments) const {
    const integer_tree& tree = std::any_cast<const integer_tree&>(arguments[0]);
    return std::any(tree.node == nullptr ? integer(0) : tree.node->value);
}
