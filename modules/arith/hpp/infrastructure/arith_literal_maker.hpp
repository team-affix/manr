#ifndef ARITH_LITERAL_MAKER_HPP
#define ARITH_LITERAL_MAKER_HPP

#include <cstdint>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"

// Makes integer literals, of any size, as nullary functors named by their decimal text, inserting each symbol's value
// into the literal table so it can be read back.
template<typename IInternSymbol, typename IMakeFunctor, typename IInsert>
struct arith_literal_maker {
    arith_literal_maker(IInternSymbol& intern_symbol, IMakeFunctor& make_functor, IInsert& insert);
    const expr* make_literal(const integer& value);
private:
    IInternSymbol& intern_symbol_;
    IMakeFunctor& make_functor_;
    IInsert& insert_;
};

#define ARITH_LITERAL_MAKER_TEMPLATE template<typename IInternSymbol, typename IMakeFunctor, typename IInsert>
#define ARITH_LITERAL_MAKER          arith_literal_maker<IInternSymbol, IMakeFunctor, IInsert>

ARITH_LITERAL_MAKER_TEMPLATE ARITH_LITERAL_MAKER::arith_literal_maker(IInternSymbol& intern_symbol,
                                                                     IMakeFunctor& make_functor,
                                                                     IInsert& insert)
    : intern_symbol_(intern_symbol)
    , make_functor_(make_functor)
    , insert_(insert) {}

ARITH_LITERAL_MAKER_TEMPLATE const expr* ARITH_LITERAL_MAKER::make_literal(const integer& value) {
    const uint32_t symbol = intern_symbol_.intern_symbol(value.str());
    insert_.insert(symbol, value);
    return make_functor_.make_functor(symbol, {});
}

#undef ARITH_LITERAL_MAKER
#undef ARITH_LITERAL_MAKER_TEMPLATE

#endif
