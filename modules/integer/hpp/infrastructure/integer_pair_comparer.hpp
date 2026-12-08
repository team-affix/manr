#ifndef INTEGER_PAIR_COMPARER_HPP
#define INTEGER_PAIR_COMPARER_HPP

#include <any>

// Whether two integer pairs are equal: the pair type's equality.
struct integer_pair_comparer {
    bool operator()(const std::any& left, const std::any& right) const;
};

#endif
