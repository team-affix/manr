#ifndef PROG_LAMBDA_MAKER_HPP
#define PROG_LAMBDA_MAKER_HPP

#include <cstddef>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/prog_symbols.hpp"

// Closes a body over its parameters as the enumerator and the decomposer write functions: `lam(b)` for one,
// `lam(lam(b))` for two, `lams(k, b)` for three or more, and the body itself for none.
template<typename IMakeLiteral, typename IMakeFunctor>
struct prog_lambda_maker {
    prog_lambda_maker(IMakeLiteral& make_literal, IMakeFunctor& make_functor, prog_symbols symbols);
    const expr* make_lambda(size_t parameters, const expr* body);
private:
    static constexpr size_t k_min_lams_parameters = 3;

    IMakeLiteral& make_literal_;
    IMakeFunctor& make_functor_;
    prog_symbols symbols_;
};

#define PROG_LAMBDA_MAKER_TEMPLATE template<typename IMakeLiteral, typename IMakeFunctor>
#define PROG_LAMBDA_MAKER          prog_lambda_maker<IMakeLiteral, IMakeFunctor>

PROG_LAMBDA_MAKER_TEMPLATE PROG_LAMBDA_MAKER::prog_lambda_maker(IMakeLiteral& make_literal, IMakeFunctor& make_functor,
                                                                prog_symbols symbols)
    : make_literal_(make_literal)
    , make_functor_(make_functor)
    , symbols_(symbols) {}

PROG_LAMBDA_MAKER_TEMPLATE const expr* PROG_LAMBDA_MAKER::make_lambda(size_t parameters, const expr* body) {
    const bool many = parameters >= k_min_lams_parameters;
    if (many)
        return make_functor_.make_functor(symbols_.lambdas, {make_literal_.make_literal(integer(parameters)), body});
    const expr* function = body;
    for (size_t parameter = 0; parameter < parameters; ++parameter)
        function = make_functor_.make_functor(symbols_.lambda, {function});
    return function;
}

#undef PROG_LAMBDA_MAKER
#undef PROG_LAMBDA_MAKER_TEMPLATE

#endif
