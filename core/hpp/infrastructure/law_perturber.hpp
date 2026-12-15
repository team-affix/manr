#ifndef LAW_PERTURBER_HPP
#define LAW_PERTURBER_HPP

#include <cstddef>
#include <utility>
#include "value_objects/expression.hpp"
#include "value_objects/law_book.hpp"

// How often, in thousandths of its moves, the law perturber applies a law that grows the syntax, unless the caller
// says otherwise.
inline constexpr size_t k_core_default_growing_law_permille = 200;

// Applies one law, chosen at random: a growing one now and then, else one that never grows. Inlining a call is one
// more law that never grows, and extracting a cut into a helper one more that grows; every law of the kind drawn is
// as likely. Whatever the law, its place is chosen at random too. Nothing is greedy: the chance of the kind alone
// leans the search towards smaller models. Returns whether the model changed.
template<typename IApplyLaw, typename IPerturbInlining, typename IPerturbExtraction, typename IDraw>
struct law_perturber {
    law_perturber(IApplyLaw& apply_law, IPerturbInlining& perturb_inlining, IPerturbExtraction& perturb_extraction,
                  IDraw& draw, law_book laws, size_t growing_permille = k_core_default_growing_law_permille);
    bool perturb_law(expression& model);
private:
    IApplyLaw& apply_law_;
    IPerturbInlining& perturb_inlining_;
    IPerturbExtraction& perturb_extraction_;
    IDraw& draw_;
    law_book laws_;
    size_t growing_permille_;
};

#define LAW_PERTURBER_TEMPLATE                                                                                     \
    template<typename IApplyLaw, typename IPerturbInlining, typename IPerturbExtraction, typename IDraw>
#define LAW_PERTURBER law_perturber<IApplyLaw, IPerturbInlining, IPerturbExtraction, IDraw>

LAW_PERTURBER_TEMPLATE
LAW_PERTURBER::law_perturber(IApplyLaw& apply_law, IPerturbInlining& perturb_inlining,
                             IPerturbExtraction& perturb_extraction, IDraw& draw, law_book laws,
                             size_t growing_permille)
    : apply_law_(apply_law)
    , perturb_inlining_(perturb_inlining)
    , perturb_extraction_(perturb_extraction)
    , draw_(draw)
    , laws_(std::move(laws))
    , growing_permille_(growing_permille) {}

LAW_PERTURBER_TEMPLATE
bool LAW_PERTURBER::perturb_law(expression& model) {
    const bool growing = draw_.draw(1000) < growing_permille_;
    const std::vector<law>& kind = growing ? laws_.growing : laws_.nongrowing;
    // The last place stands for the law between contexts of the kind.
    const size_t chosen = draw_.draw(kind.size() + 1);
    const bool between_contexts = chosen == kind.size();
    if (between_contexts && growing) return perturb_extraction_.perturb_extraction(model);
    if (between_contexts) return perturb_inlining_.perturb_inlining(model);
    return apply_law_.try_apply_law(model, kind[chosen]);
}

#undef LAW_PERTURBER_TEMPLATE
#undef LAW_PERTURBER

#endif
