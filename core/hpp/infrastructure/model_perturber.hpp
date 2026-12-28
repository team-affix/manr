#ifndef MODEL_PERTURBER_HPP
#define MODEL_PERTURBER_HPP

#include <cstddef>
#include "value_objects/choice_options.hpp"
#include "value_objects/expression.hpp"
#include "debug_assert.hpp"

// Makes one move of the search on a model: the kind of move is chosen, then made. The kinds are four, in order: a law,
// a helper move, a merge of two nodes that compute the same bits, and a cut replacement (synthesis); the first three
// weigh their thousandths, and synthesis the rest. Returns whether the model changed.
template<typename IChoose, typename IPerturbLaw, typename IPerturbHelpers, typename IPerturbMerge,
         typename IPerturbSynthesis>
struct model_perturber {
    model_perturber(IChoose& choose, IPerturbLaw& perturb_law, IPerturbHelpers& perturb_helpers,
                    IPerturbMerge& perturb_merge, IPerturbSynthesis& perturb_synthesis, size_t law_permille,
                    size_t helper_permille, size_t merge_permille);
    bool perturb_model(expression& model);
private:
    IChoose& choose_;
    IPerturbLaw& perturb_law_;
    IPerturbHelpers& perturb_helpers_;
    IPerturbMerge& perturb_merge_;
    IPerturbSynthesis& perturb_synthesis_;
    size_t law_permille_;
    size_t helper_permille_;
    size_t merge_permille_;
};

#define MODEL_PERTURBER_TEMPLATE                                                                                     \
    template<typename IChoose, typename IPerturbLaw, typename IPerturbHelpers, typename IPerturbMerge,               \
             typename IPerturbSynthesis>
#define MODEL_PERTURBER model_perturber<IChoose, IPerturbLaw, IPerturbHelpers, IPerturbMerge, IPerturbSynthesis>

MODEL_PERTURBER_TEMPLATE
MODEL_PERTURBER::model_perturber(IChoose& choose, IPerturbLaw& perturb_law, IPerturbHelpers& perturb_helpers,
                                 IPerturbMerge& perturb_merge, IPerturbSynthesis& perturb_synthesis,
                                 size_t law_permille, size_t helper_permille, size_t merge_permille)
    : choose_(choose)
    , perturb_law_(perturb_law)
    , perturb_helpers_(perturb_helpers)
    , perturb_merge_(perturb_merge)
    , perturb_synthesis_(perturb_synthesis)
    , law_permille_(law_permille)
    , helper_permille_(helper_permille)
    , merge_permille_(merge_permille) {}

MODEL_PERTURBER_TEMPLATE
bool MODEL_PERTURBER::perturb_model(expression& model) {
    const size_t others = law_permille_ + helper_permille_ + merge_permille_;
    DEBUG_ASSERT(others <= 1000);
    const size_t kind = choose_.choose(
        choice_options{.count = 4, .weights = {law_permille_, helper_permille_, merge_permille_, 1000 - others}});
    if (kind == 0) return perturb_law_.perturb_law(model);
    if (kind == 1) return perturb_helpers_.perturb_helpers(model);
    if (kind == 2) return perturb_merge_.perturb_merge(model);
    return perturb_synthesis_.perturb_synthesis(model);
}

#undef MODEL_PERTURBER_TEMPLATE
#undef MODEL_PERTURBER

#endif
