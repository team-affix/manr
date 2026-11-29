#ifndef ABS_SUBSTITUTER_HPP
#define ABS_SUBSTITUTER_HPP

#include <cstddef>
#include <optional>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"

// Capture-free de Bruijn substitution: e with `value` for the index `index`, `value` shifted by the binders it enters
// (and `index` raised with them); no other index moves.
template<typename IFindIndex, typename IShiftIndices, typename ICountBound, typename IMakeFunctor>
struct abs_substituter {
    abs_substituter(IFindIndex& find_index,
                    IShiftIndices& shift_indices,
                    ICountBound& count_bound,
                    IMakeFunctor& make_functor);
    const expr* substitute(const expr* e, size_t index, const expr* value);
private:
    IFindIndex& find_index_;
    IShiftIndices& shift_indices_;
    ICountBound& count_bound_;
    IMakeFunctor& make_functor_;
};

#define ABS_SUBSTITUTER_TEMPLATE \
    template<typename IFindIndex, typename IShiftIndices, typename ICountBound, typename IMakeFunctor>
#define ABS_SUBSTITUTER abs_substituter<IFindIndex, IShiftIndices, ICountBound, IMakeFunctor>

ABS_SUBSTITUTER_TEMPLATE ABS_SUBSTITUTER::abs_substituter(IFindIndex& find_index,
                                                          IShiftIndices& shift_indices,
                                                          ICountBound& count_bound,
                                                          IMakeFunctor& make_functor)
    : find_index_(find_index)
    , shift_indices_(shift_indices)
    , count_bound_(count_bound)
    , make_functor_(make_functor) {}

ABS_SUBSTITUTER_TEMPLATE const expr* ABS_SUBSTITUTER::substitute(const expr* e, size_t index, const expr* value) {
    const std::optional<size_t> found = find_index_.find_index(e);
    if (found.has_value())
        return found.value() == index ? value : e;
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || functor->args.empty())
        return e;
    std::vector<const expr*> args;
    args.reserve(functor->args.size());
    for (size_t position = 0; position < functor->args.size(); ++position) {
        const size_t bound = count_bound_.count_bound(e, position);
        const expr* shifted = bound == 0 ? value : shift_indices_.shift(value, static_cast<int>(bound), 0);
        args.push_back(substitute(functor->args[position], index + bound, shifted));
    }
    return make_functor_.make_functor(functor->id, args);
}

#undef ABS_SUBSTITUTER
#undef ABS_SUBSTITUTER_TEMPLATE

#endif
