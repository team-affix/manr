#ifndef INTEGER_TREE_HPP
#define INTEGER_TREE_HPP

#include <memory>
#include "value_objects/integer.hpp"

struct integer_tree_node;

// A binary tree of integers: the tree domain's one base type. Empty when it has no node. Its subtrees are shared, so
// a tree is cheap to copy; `==` compares nodes by address, and the tree comparer is its value equality.
struct integer_tree {
    std::shared_ptr<const integer_tree_node> node;
    bool operator==(const integer_tree&) const = default;
};

// A tree's root: its integer and its two subtrees. It shares this file with the tree, which holds it: the two types
// are mutually recursive.
struct integer_tree_node {
    integer value;
    integer_tree left;
    integer_tree right;
    bool operator==(const integer_tree_node&) const = default;
};

#endif
