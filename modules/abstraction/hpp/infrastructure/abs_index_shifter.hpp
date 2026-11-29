#ifndef ABS_INDEX_SHIFTER_HPP
#define ABS_INDEX_SHIFTER_HPP

#include <cstddef>
#include <optional>
#include <variant>
#include <vector>
#include "value_objects/expr.hpp"

// Moves a term under or out of binders: every index of e at or past `cutoff` binders out moved by `amount`. A binder
// of e (`lam`, `lams`, `let`'s second argument) raises the cutoff inside it by the binders it introduces.
template<typename IFindIndex, typename IMakeIndex, typename ICountBound, typename IMakeFunctor>
struct abs_index_shifter {
    abs_index_shifter(IFindIndex& find_index,
                      IMakeIndex& make_index,
                      ICountBound& count_bound,
                      IMakeFunctor& make_functor);
    const expr* shift(const expr* e, int amount, size_t cutoff);
private:
    IFindIndex& find_index_;
    IMakeIndex& make_index_;
    ICountBound& count_bound_;
    IMakeFunctor& make_functor_;
};

#define ABS_INDEX_SHIFTER_TEMPLATE \
    template<typename IFindIndex, typename IMakeIndex, typename ICountBound, typename IMakeFunctor>
#define ABS_INDEX_SHIFTER abs_index_shifter<IFindIndex, IMakeIndex, ICountBound, IMakeFunctor>

ABS_INDEX_SHIFTER_TEMPLATE ABS_INDEX_SHIFTER::abs_index_shifter(IFindIndex& find_index,
                                                                IMakeIndex& make_index,
                                                                ICountBound& count_bound,
                                                                IMakeFunctor& make_functor)
    : find_index_(find_index)
    , make_index_(make_index)
    , count_bound_(count_bound)
    , make_functor_(make_functor) {}

ABS_INDEX_SHIFTER_TEMPLATE const expr* ABS_INDEX_SHIFTER::shift(const expr* e, int amount, size_t cutoff) {
    const std::optional<size_t> index = find_index_.find_index(e);
    if (index.has_value())
        return index.value() < cutoff ? e : make_index_.make_index(index.value() + amount);
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || functor->args.empty())
        return e;
    std::vector<const expr*> args;
    args.reserve(functor->args.size());
    for (size_t position = 0; position < functor->args.size(); ++position)
        args.push_back(shift(functor->args[position], amount, cutoff + count_bound_.count_bound(e, position)));
    return make_functor_.make_functor(functor->id, args);
}

#undef ABS_INDEX_SHIFTER
#undef ABS_INDEX_SHIFTER_TEMPLATE

#endif
