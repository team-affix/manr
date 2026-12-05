#ifndef POSITION_COMPARER_HPP
#define POSITION_COMPARER_HPP

#include <memory>
#include "value_objects/position.hpp"

// Orders positions held by pointer, the null root first, then by the positions' own order. For ordered containers
// keyed by position.
struct position_comparer {
    bool operator()(const std::shared_ptr<const position>& left, const std::shared_ptr<const position>& right) const;
};

#endif
