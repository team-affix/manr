#ifndef TREE_SPLITTER_HPP
#define TREE_SPLITTER_HPP

#include <any>
#include <optional>
#include "value_objects/recursion_value_split.hpp"

// Splits a tree node into its integer and its left and right subtrees; the empty tree does not split.
struct tree_splitter {
    std::optional<recursion_value_split> split_value(const std::any& split) const;
};

#endif
