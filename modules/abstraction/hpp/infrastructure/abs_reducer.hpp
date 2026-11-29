#ifndef ABS_REDUCER_HPP
#define ABS_REDUCER_HPP

#include <cstddef>
#include <optional>
#include <unordered_map>
#include <variant>
#include <vector>
#include "value_objects/abs_symbols.hpp"
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"

constexpr size_t k_abs_default_max_reductions = 10000;

// Reduces an expression to one without helpers: every `let(v, b)` and every `app(lam(b), a)` is beta-reduced, b with
// its `#0` replaced by the argument (`app(lams(k, b), a)` takes the outermost of its k binders: `#(k-1)`, leaving
// `lams(k-1, ..)`),
// by capture-free de Bruijn substitution (an index that points past a binder is
// shifted as the term moves). Everything else is kept, and reduced inside, so the result is an ordinary expression of
// the domain, ready for its evaluator. An `app` whose function is not a lambda stays. Nothing when a reduction does not
// finish within `max_reductions` beta steps (recursion may not terminate). Results are memoized per expression.
template<typename ISubstituteIndex, typename IShiftIndices, typename ICountBinders, typename IMakeLiteral,
         typename IMakeFunctor>
struct abs_reducer {
    abs_reducer(ISubstituteIndex& substitute_index,
                IShiftIndices& shift_indices,
                ICountBinders& count_binders,
                IMakeLiteral& make_literal,
                IMakeFunctor& make_functor,
                abs_symbols symbols,
                size_t max_reductions = k_abs_default_max_reductions);
    std::optional<const expr*> reduce(const expr* e);
private:
    std::optional<const expr*> reduce_within(const expr* e, size_t& budget);
    std::optional<const expr*> apply(const expr* body, const expr* argument, size_t& budget);

    ISubstituteIndex& substitute_index_;
    IShiftIndices& shift_indices_;
    ICountBinders& count_binders_;
    IMakeLiteral& make_literal_;
    IMakeFunctor& make_functor_;
    abs_symbols symbols_;
    size_t max_reductions_;
    std::unordered_map<const expr*, const expr*> reduced_;
};

#define ABS_REDUCER_TEMPLATE                                                                                   \
    template<typename ISubstituteIndex, typename IShiftIndices, typename ICountBinders, typename IMakeLiteral, \
             typename IMakeFunctor>
#define ABS_REDUCER abs_reducer<ISubstituteIndex, IShiftIndices, ICountBinders, IMakeLiteral, IMakeFunctor>

ABS_REDUCER_TEMPLATE ABS_REDUCER::abs_reducer(ISubstituteIndex& substitute_index,
                                               IShiftIndices& shift_indices,
                                               ICountBinders& count_binders,
                                               IMakeLiteral& make_literal,
                                               IMakeFunctor& make_functor,
                                               abs_symbols symbols,
                                               size_t max_reductions)
    : substitute_index_(substitute_index)
    , shift_indices_(shift_indices)
    , count_binders_(count_binders)
    , make_literal_(make_literal)
    , make_functor_(make_functor)
    , symbols_(symbols)
    , max_reductions_(max_reductions)
    , reduced_() {}

ABS_REDUCER_TEMPLATE std::optional<const expr*> ABS_REDUCER::reduce(const expr* e) {
    const auto known = reduced_.find(e);
    if (known != reduced_.end())
        return known->second;
    size_t budget = max_reductions_;
    const std::optional<const expr*> result = reduce_within(e, budget);
    if (result.has_value())
        reduced_.emplace(e, result.value());
    return result;
}

ABS_REDUCER_TEMPLATE std::optional<const expr*> ABS_REDUCER::reduce_within(const expr* e, size_t& budget) {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || functor->args.empty())
        return e;
    const bool binding = functor->id == symbols_.binding && functor->args.size() == 2;
    if (binding)
        return apply(functor->args[1], functor->args[0], budget);
    std::vector<const expr*> args;
    args.reserve(functor->args.size());
    for (const expr* arg : functor->args) {
        const std::optional<const expr*> reduced = reduce_within(arg, budget);
        if (!reduced.has_value())
            return std::nullopt;
        args.push_back(reduced.value());
    }
    const bool application = functor->id == symbols_.application && args.size() == 2;
    const size_t binders = application ? count_binders_.count_binders(args[0]) : 0;
    if (binders == 0)
        return make_functor_.make_functor(functor->id, args);
    // the outermost binder takes the argument; a `lams` keeps the rest
    const expr* body = std::get<expr::functor>(args[0]->content).args.back();
    const expr* rest = binders == 1   ? body
                       : binders == 2 ? make_functor_.make_functor(symbols_.lambda, {body})
                                      : make_functor_.make_functor(
                                            symbols_.lambdas, {make_literal_.make_literal(integer(binders - 1)), body});
    return apply(rest, args[1], budget);
}

// The lambda body with the argument for `#0`, reduced: shift(substitute(body, 0, shift(argument, 1, 0)), -1, 0).
ABS_REDUCER_TEMPLATE std::optional<const expr*> ABS_REDUCER::apply(
    const expr* body, const expr* argument, size_t& budget) {
    if (budget == 0)
        return std::nullopt;
    --budget;
    const expr* lifted = shift_indices_.shift(argument, 1, 0);
    const expr* substituted = shift_indices_.shift(substitute_index_.substitute(body, 0, lifted), -1, 0);
    return reduce_within(substituted, budget);
}

#undef ABS_REDUCER
#undef ABS_REDUCER_TEMPLATE

#endif
