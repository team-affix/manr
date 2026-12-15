#ifndef LAW_PERTURBER_HPP
#define LAW_PERTURBER_HPP

#include <cstddef>
#include <utility>
#include "value_objects/expression.hpp"
#include "value_objects/law_book.hpp"

// How often, in thousandths of its moves, the law perturber applies a law that grows the syntax, unless the caller
// says otherwise.
inline constexpr size_t k_core_default_growing_law_permille = 200;

// Applies one law, chosen at random: a growing one now and then, else one that never grows. Inlining a call of a
// helper is one more growing law, whether or not it would grow the model: helpers are kept for reuse, so they are
// undone rarely; every law of the kind drawn is as likely. (Extracting a cut is left to helper moves, which extract only a cut another place can
// call too.) Whatever the law, its place is chosen at random too. Nothing is greedy: the chance of the kind alone
// leans the search towards smaller models. Returns whether the model changed.
template<typename IApplyLaw, typename IPerturbInlining, typename IDraw>
struct law_perturber {
    law_perturber(IApplyLaw& apply_law, IPerturbInlining& perturb_inlining, IDraw& draw, law_book laws,
                  size_t growing_permille = k_core_default_growing_law_permille);
    bool perturb_law(expression& model);
private:
    IApplyLaw& apply_law_;
    IPerturbInlining& perturb_inlining_;
    IDraw& draw_;
    law_book laws_;
    size_t growing_permille_;
};

#define LAW_PERTURBER_TEMPLATE template<typename IApplyLaw, typename IPerturbInlining, typename IDraw>
#define LAW_PERTURBER law_perturber<IApplyLaw, IPerturbInlining, IDraw>

LAW_PERTURBER_TEMPLATE
LAW_PERTURBER::law_perturber(IApplyLaw& apply_law, IPerturbInlining& perturb_inlining, IDraw& draw, law_book laws,
                             size_t growing_permille)
    : apply_law_(apply_law)
    , perturb_inlining_(perturb_inlining)
    , draw_(draw)
    , laws_(std::move(laws))
    , growing_permille_(growing_permille) {}

LAW_PERTURBER_TEMPLATE
bool LAW_PERTURBER::perturb_law(expression& model) {
    const bool growing = draw_.draw(1000) < growing_permille_;
    const std::vector<law>& kind = growing ? laws_.growing : laws_.nongrowing;
    // Among growing laws, the last place stands for inlining.
    const size_t chosen = draw_.draw(kind.size() + (growing ? 1 : 0));
    if (chosen == kind.size()) return perturb_inlining_.perturb_inlining(model);
    return apply_law_.try_apply_law(model, kind[chosen]);
}

#undef LAW_PERTURBER_TEMPLATE
#undef LAW_PERTURBER

#endif
