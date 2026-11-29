#ifndef LIST_ELEMENT_FINDER_HPP
#define LIST_ELEMENT_FINDER_HPP

#include <optional>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/list_symbols.hpp"

// The elements of a list value `cons(e1, cons(e2, ... nil))`, in order. Any expression that is not such a chain has
// no elements.
struct list_element_finder {
    list_element_finder(list_symbols symbols);
    std::optional<std::vector<const expr*>> find_elements(const expr* e) const;
private:
    list_symbols symbols_;
};

#endif
