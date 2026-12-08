#ifndef INTEGER_COMPARER_HPP
#define INTEGER_COMPARER_HPP

#include <any>

// Whether two integers are equal: the integer type's equality.
struct integer_comparer {
    bool operator()(const std::any& left, const std::any& right) const;
};

#endif
