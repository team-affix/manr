#ifndef TREE_PRINTER_HPP
#define TREE_PRINTER_HPP

#include <any>
#include <string>
#include "value_objects/integer_tree.hpp"

// Prints a tree as `(left value right)`, the empty tree as `.`: `(. 2 (. 5 .))`. The tree type's format.
struct tree_printer {
    std::string operator()(const std::any& printed) const;
private:
    static std::string print_tree(const integer_tree& printed);
};

#endif
