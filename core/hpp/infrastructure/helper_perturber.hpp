#ifndef HELPER_PERTURBER_HPP
#define HELPER_PERTURBER_HPP

#include <cstddef>
#include "value_objects/expression.hpp"

// How often, in thousandths of its moves, the helper perturber reuses the model's helpers instead of creating one,
// unless the caller says otherwise.
inline constexpr size_t k_core_default_reuse_permille = 500;

// Makes one helper move, chosen at random: reusing the helpers the model has on cuts across it, or creating one that
// two places share. Returns whether the model changed.
template<typename IReuseHelpers, typename ICreateHelper, typename IDraw>
struct helper_perturber {
    helper_perturber(IReuseHelpers& reuse_helpers, ICreateHelper& create_helper, IDraw& draw,
                     size_t reuse_permille = k_core_default_reuse_permille);
    bool perturb_helpers(expression& model);
private:
    IReuseHelpers& reuse_helpers_;
    ICreateHelper& create_helper_;
    IDraw& draw_;
    size_t reuse_permille_;
};

#define HELPER_PERTURBER_TEMPLATE template<typename IReuseHelpers, typename ICreateHelper, typename IDraw>
#define HELPER_PERTURBER helper_perturber<IReuseHelpers, ICreateHelper, IDraw>

HELPER_PERTURBER_TEMPLATE
HELPER_PERTURBER::helper_perturber(IReuseHelpers& reuse_helpers, ICreateHelper& create_helper, IDraw& draw,
                                   size_t reuse_permille)
    : reuse_helpers_(reuse_helpers)
    , create_helper_(create_helper)
    , draw_(draw)
    , reuse_permille_(reuse_permille) {}

HELPER_PERTURBER_TEMPLATE
bool HELPER_PERTURBER::perturb_helpers(expression& model) {
    const bool reusing = draw_.draw(1000) < reuse_permille_;
    if (reusing) return reuse_helpers_.try_reuse_helpers(model);
    return create_helper_.try_create_helper(model);
}

#undef HELPER_PERTURBER_TEMPLATE
#undef HELPER_PERTURBER

#endif
