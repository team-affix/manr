#ifndef RECURSION_VALUE_SPLIT_HPP
#define RECURSION_VALUE_SPLIT_HPP

#include <any>
#include <vector>

// A value of a recursive type taken apart one level: the fields it holds and the values of its own type below it, in
// order. A tree node splits into its integer and its two subtrees, a list into its head and its tail, a count into
// itself and the count one less.
struct recursion_value_split {
    std::vector<std::any> fields;
    std::vector<std::any> children;
};

#endif
