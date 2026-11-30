#ifndef ABS_BINDER_COUNTER_HPP
#define ABS_BINDER_COUNTER_HPP

#include <cstddef>
#include <optional>
#include <variant>
#include "value_objects/abs_symbols.hpp"
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"

constexpr size_t k_abs_max_binders = 1024;

// How many binders a binder node itself introduces, for walking scopes: `lam(b)` binds one, `lams(k, b)` binds k.
template<typename IFindLiteralValue>
struct abs_binder_counter {
    abs_binder_counter(IFindLiteralValue& find_literal_value, abs_symbols symbols);
    // 1 for `lam`, k for `lams(k, b)`, 0 for anything else.
    size_t count_binders(const expr* e) const;
private:
    IFindLiteralValue& find_literal_value_;
    abs_symbols symbols_;
};

#define ABS_BINDER_COUNTER_TEMPLATE template<typename IFindLiteralValue>
#define ABS_BINDER_COUNTER          abs_binder_counter<IFindLiteralValue>

ABS_BINDER_COUNTER_TEMPLATE ABS_BINDER_COUNTER::abs_binder_counter(IFindLiteralValue& find_literal_value,
                                                                   abs_symbols symbols)
    : find_literal_value_(find_literal_value)
    , symbols_(symbols) {}

ABS_BINDER_COUNTER_TEMPLATE size_t ABS_BINDER_COUNTER::count_binders(const expr* e) const {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr)
        return 0;
    const bool lambda = functor->id == symbols_.lambda && functor->args.size() == 1;
    if (lambda)
        return 1;
    const bool lambdas = functor->id == symbols_.lambdas && functor->args.size() == 2;
    if (!lambdas)
        return 0;
    const std::optional<integer> count = find_literal_value_.find_value(functor->args[0]);
    const bool valid = count.has_value() && count.value() >= 1 && count.value() <= k_abs_max_binders;
    return valid ? count.value().template convert_to<size_t>() : 0;
}

#undef ABS_BINDER_COUNTER
#undef ABS_BINDER_COUNTER_TEMPLATE

#endif
