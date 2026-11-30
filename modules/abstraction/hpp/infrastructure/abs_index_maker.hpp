#ifndef ABS_INDEX_MAKER_HPP
#define ABS_INDEX_MAKER_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include "value_objects/expr.hpp"

constexpr size_t k_abs_prepared_indices = 32;

// Makes de Bruijn indices as nullary symbols `#0`, `#1`, ..., interning each symbol into the index table the first
// time it is needed. The first `count` are made up front, so an index written elsewhere (by a parser, or as `#0` in a
// fitting variable) is recognized; larger ones are interned when made.
template<typename IInternSymbol, typename IMakeFunctor, typename ISize, typename IGetSymbol, typename IInsert>
struct abs_index_maker {
    abs_index_maker(IInternSymbol& intern_symbol,
                    IMakeFunctor& make_functor,
                    ISize& size,
                    IGetSymbol& get_symbol,
                    IInsert& insert,
                    size_t count);
    const expr* make_index(size_t index);
private:
    IInternSymbol& intern_symbol_;
    IMakeFunctor& make_functor_;
    ISize& size_;
    IGetSymbol& get_symbol_;
    IInsert& insert_;
};

#define ABS_INDEX_MAKER_TEMPLATE \
    template<typename IInternSymbol, typename IMakeFunctor, typename ISize, typename IGetSymbol, typename IInsert>
#define ABS_INDEX_MAKER abs_index_maker<IInternSymbol, IMakeFunctor, ISize, IGetSymbol, IInsert>

ABS_INDEX_MAKER_TEMPLATE ABS_INDEX_MAKER::abs_index_maker(IInternSymbol& intern_symbol,
                                                          IMakeFunctor& make_functor,
                                                          ISize& size,
                                                          IGetSymbol& get_symbol,
                                                          IInsert& insert,
                                                          size_t count)
    : intern_symbol_(intern_symbol)
    , make_functor_(make_functor)
    , size_(size)
    , get_symbol_(get_symbol)
    , insert_(insert) {
    for (size_t index = 0; index < count; ++index)
        make_index(index);
}

ABS_INDEX_MAKER_TEMPLATE const expr* ABS_INDEX_MAKER::make_index(size_t index) {
    while (size_.size() <= index)
        insert_.insert(intern_symbol_.intern_symbol("#" + std::to_string(size_.size())));
    return make_functor_.make_functor(get_symbol_.get_symbol(index), {});
}

#undef ABS_INDEX_MAKER
#undef ABS_INDEX_MAKER_TEMPLATE

#endif
