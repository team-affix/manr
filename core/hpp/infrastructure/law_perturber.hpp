#ifndef LAW_PERTURBER_HPP
#define LAW_PERTURBER_HPP

#include <algorithm>
#include <cstddef>
#include <utility>
#include "value_objects/choice_options.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/law_book.hpp"

// Applies one law, chosen at random: a growing one now and then (how often, in thousandths, is read afresh each time,
// so a schedule may change it), else one that never grows. Inlining a call of a
// helper is one more growing law, whether or not it would grow the model: helpers are kept for reuse, so they are
// undone rarely; every law of the kind drawn is as likely. (Extracting a cut is left to helper moves, which extract only a cut another place can
// call too.) Whatever the law, its place is chosen at random too. Nothing is greedy: the chance of the kind alone
// leans the search towards smaller models. Returns whether the model changed.
template<typename IApplyLaw, typename IPerturbInlining, typename IGetGrowingPermille, typename IChoose>
struct law_perturber {
    law_perturber(IApplyLaw& apply_law, IPerturbInlining& perturb_inlining,
                  IGetGrowingPermille& get_growing_permille, IChoose& choose, law_book laws);
    bool perturb_law(expression& model);
private:
    IApplyLaw& apply_law_;
    IPerturbInlining& perturb_inlining_;
    IGetGrowingPermille& get_growing_permille_;
    IChoose& choose_;
    law_book laws_;
};

#define LAW_PERTURBER_TEMPLATE                                                                                     \
    template<typename IApplyLaw, typename IPerturbInlining, typename IGetGrowingPermille, typename IChoose>
#define LAW_PERTURBER law_perturber<IApplyLaw, IPerturbInlining, IGetGrowingPermille, IChoose>

LAW_PERTURBER_TEMPLATE
LAW_PERTURBER::law_perturber(IApplyLaw& apply_law, IPerturbInlining& perturb_inlining,
                             IGetGrowingPermille& get_growing_permille, IChoose& choose, law_book laws)
    : apply_law_(apply_law)
    , perturb_inlining_(perturb_inlining)
    , get_growing_permille_(get_growing_permille)
    , choose_(choose)
    , laws_(std::move(laws)) {}

LAW_PERTURBER_TEMPLATE
bool LAW_PERTURBER::perturb_law(expression& model) {
    const size_t growing_permille = std::min<size_t>(1000, get_growing_permille_.get_growing_permille());
    const bool growing =
        choose_.choose(choice_options{.count = 2, .weights = {growing_permille, 1000 - growing_permille}}) == 0;
    const std::vector<law>& kind = growing ? laws_.growing : laws_.nongrowing;
    // Among growing laws, the last place stands for inlining.
    const size_t chosen = choose_.choose(choice_options{.count = kind.size() + (growing ? 1 : 0), .weights = {}});
    if (chosen == kind.size()) return perturb_inlining_.perturb_inlining(model);
    return apply_law_.try_apply_law(model, kind[chosen]);
}

#undef LAW_PERTURBER_TEMPLATE
#undef LAW_PERTURBER

#endif
