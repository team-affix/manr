#ifndef HELPER_PERTURBER_HPP
#define HELPER_PERTURBER_HPP

#include <algorithm>
#include <cstddef>
#include "value_objects/choice_options.hpp"
#include "value_objects/expression.hpp"

// How often, in thousandths of its moves, the helper perturber reuses the model's helpers instead of creating one,
// unless the caller says otherwise.
inline constexpr size_t k_core_default_reuse_permille = 500;

// Makes one helper move, chosen at random: reusing the helpers the model has on cuts across it, or creating one that
// two places share. Returns whether the model changed.
template<typename IReuseHelpers, typename ICreateHelper, typename IChoose>
struct helper_perturber {
    helper_perturber(IReuseHelpers& reuse_helpers, ICreateHelper& create_helper, IChoose& choose,
                     size_t reuse_permille = k_core_default_reuse_permille);
    bool perturb_helpers(expression& model);
private:
    IReuseHelpers& reuse_helpers_;
    ICreateHelper& create_helper_;
    IChoose& choose_;
    size_t reuse_permille_;
};

#define HELPER_PERTURBER_TEMPLATE template<typename IReuseHelpers, typename ICreateHelper, typename IChoose>
#define HELPER_PERTURBER helper_perturber<IReuseHelpers, ICreateHelper, IChoose>

HELPER_PERTURBER_TEMPLATE
HELPER_PERTURBER::helper_perturber(IReuseHelpers& reuse_helpers, ICreateHelper& create_helper, IChoose& choose,
                                   size_t reuse_permille)
    : reuse_helpers_(reuse_helpers)
    , create_helper_(create_helper)
    , choose_(choose)
    , reuse_permille_(reuse_permille) {}

HELPER_PERTURBER_TEMPLATE
bool HELPER_PERTURBER::perturb_helpers(expression& model) {
    const size_t reuse_permille = std::min<size_t>(1000, reuse_permille_);
    const bool reusing =
        choose_.choose(choice_options{.count = 2, .weights = {reuse_permille, 1000 - reuse_permille}}) == 0;
    if (reusing) return reuse_helpers_.try_reuse_helpers(model);
    return create_helper_.try_create_helper(model);
}

#undef HELPER_PERTURBER_TEMPLATE
#undef HELPER_PERTURBER

#endif
