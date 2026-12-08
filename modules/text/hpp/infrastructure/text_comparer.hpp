#ifndef TEXT_COMPARER_HPP
#define TEXT_COMPARER_HPP

#include <any>

// Whether two texts are equal: the text type's equality.
struct text_comparer {
    bool operator()(const std::any& left, const std::any& right) const;
};

#endif
