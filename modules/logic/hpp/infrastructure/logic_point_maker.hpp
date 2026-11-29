#ifndef LOGIC_POINT_MAKER_HPP
#define LOGIC_POINT_MAKER_HPP

#include <cstddef>
#include <cstdint>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"

// The input `point(v1, ..., vk)` of a truth table's row: the i-th coordinate is bit i of the row, as the literal 0 or
// 1, for a table of `width` k.
template<typename IMakeLiteral, typename IMakeFunctor>
struct logic_point_maker {
    logic_point_maker(IMakeLiteral& make_literal, IMakeFunctor& make_functor, uint32_t point_symbol);
    const expr* make_point(uint64_t row, size_t width);
private:
    IMakeLiteral& make_literal_;
    IMakeFunctor& make_functor_;
    uint32_t point_symbol_;
};

#define LOGIC_POINT_MAKER_TEMPLATE template<typename IMakeLiteral, typename IMakeFunctor>
#define LOGIC_POINT_MAKER          logic_point_maker<IMakeLiteral, IMakeFunctor>

LOGIC_POINT_MAKER_TEMPLATE LOGIC_POINT_MAKER::logic_point_maker(IMakeLiteral& make_literal,
                                                               IMakeFunctor& make_functor,
                                                               uint32_t point_symbol)
    : make_literal_(make_literal)
    , make_functor_(make_functor)
    , point_symbol_(point_symbol) {}

LOGIC_POINT_MAKER_TEMPLATE const expr* LOGIC_POINT_MAKER::make_point(uint64_t row, size_t width) {
    std::vector<const expr*> coordinates;
    coordinates.reserve(width);
    for (size_t position = 0; position < width; ++position)
        coordinates.push_back(make_literal_.make_literal(integer((row >> position) & 1)));
    return make_functor_.make_functor(point_symbol_, coordinates);
}

#undef LOGIC_POINT_MAKER
#undef LOGIC_POINT_MAKER_TEMPLATE

#endif
