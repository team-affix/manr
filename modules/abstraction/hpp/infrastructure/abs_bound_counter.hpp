#ifndef ABS_BOUND_COUNTER_HPP
#define ABS_BOUND_COUNTER_HPP

#include <cstddef>
#include <variant>
#include "value_objects/abs_symbols.hpp"
#include "value_objects/expr.hpp"

// How many binders the argument at `position` of a functor `parent` sits under, introduced by the parent itself:
// a `lam`'s body 1, a `lams(k, b)`'s body k, a `let`'s second argument 1, anything else 0.
template<typename ICountBinders>
struct abs_bound_counter {
    abs_bound_counter(ICountBinders& count_binders, abs_symbols symbols);
    size_t count_bound(const expr* parent, size_t position) const;
private:
    ICountBinders& count_binders_;
    abs_symbols symbols_;
};

#define ABS_BOUND_COUNTER_TEMPLATE template<typename ICountBinders>
#define ABS_BOUND_COUNTER          abs_bound_counter<ICountBinders>

ABS_BOUND_COUNTER_TEMPLATE ABS_BOUND_COUNTER::abs_bound_counter(ICountBinders& count_binders, abs_symbols symbols)
    : count_binders_(count_binders)
    , symbols_(symbols) {}

ABS_BOUND_COUNTER_TEMPLATE size_t ABS_BOUND_COUNTER::count_bound(const expr* parent, size_t position) const {
    const expr::functor& functor = std::get<expr::functor>(parent->content);
    if (functor.id == symbols_.binding)
        return position == 1 ? 1 : 0;
    const bool body = position + 1 == functor.args.size();
    return body ? count_binders_.count_binders(parent) : 0;
}

#undef ABS_BOUND_COUNTER
#undef ABS_BOUND_COUNTER_TEMPLATE

#endif
