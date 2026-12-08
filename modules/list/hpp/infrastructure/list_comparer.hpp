#ifndef LIST_COMPARER_HPP
#define LIST_COMPARER_HPP

#include <any>

// Whether two lists are equal: the list type's equality.
struct list_comparer {
    bool operator()(const std::any& left, const std::any& right) const;
};

#endif
