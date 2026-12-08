#include "infrastructure/tree_node_callable.hpp"

#include <memory>
#include "value_objects/integer.hpp"
#include "value_objects/integer_tree.hpp"

std::any tree_node_callable::operator()(record&, size_t&, const std::any* arguments) const {
    return std::any(integer_tree{.node = std::make_shared<const integer_tree_node>(
                                     integer_tree_node{.value = std::any_cast<const integer&>(arguments[0]),
                                                       .left = std::any_cast<const integer_tree&>(arguments[1]),
                                                       .right = std::any_cast<const integer_tree&>(arguments[2])})});
}
