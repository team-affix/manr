#ifndef TREE_COMPARER_HPP
#define TREE_COMPARER_HPP

#include <any>
#include "value_objects/integer_tree.hpp"

// Whether two trees are equal, node for node: the tree type's equality.
struct tree_comparer {
    bool operator()(const std::any& left, const std::any& right) const;
private:
    static bool compare_trees(const integer_tree& left, const integer_tree& right);
};

#endif
