#ifndef BOOLEAN_COMPARER_HPP
#define BOOLEAN_COMPARER_HPP

#include <any>

// Whether two truth values are equal: the boolean type's equality.
struct boolean_comparer {
    bool operator()(const std::any& left, const std::any& right) const;
};

#endif
