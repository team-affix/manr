#include "infrastructure/tree_printer.hpp"

std::string tree_printer::operator()(const std::any& printed) const {
    return print_tree(std::any_cast<const integer_tree&>(printed));
}

std::string tree_printer::print_tree(const integer_tree& printed) {
    if (printed.node == nullptr) return ".";
    return "(" + print_tree(printed.node->left) + " " + printed.node->value.str() + " " +
           print_tree(printed.node->right) + ")";
}
