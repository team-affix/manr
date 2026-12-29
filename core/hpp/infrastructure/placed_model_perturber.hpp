#ifndef PLACED_MODEL_PERTURBER_HPP
#define PLACED_MODEL_PERTURBER_HPP

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/dag_merge.hpp"
#include "value_objects/dag_rewrite.hpp"
#include "value_objects/dag_rewrites.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "debug_assert.hpp"

// Makes one move of shared syntax at a place, every step a choice offering only what is valid there. The place, a node
// of the model or a helper, is chosen first and kept for the cut makers of the moves that grow a cut from it. Then a
// kind of move, with the odds in thousandths that the caller gives, each kind offered only if it can be made there: a
// law that never grows the model, if one can be written there; a law that may, or inlining the place's call, if one
// can be written there or the place calls a helper; a merge into a partner computing the same bits, if one has usages
// left that make no cycle; reusing a helper, if there is one; creating a helper; and cut replacement. Laws grow the
// model with the odds in thousandths of the growing store, and helpers are reused rather than created with the odds
// the caller gives. Within a kind of law or of merge, each way is as likely; reuse, creation and cut replacement make
// their own choices. A merge frees nodes and never adds one, so it is always made. Returns whether the model changed.
template<typename IChooseRoot, typename ISetPlace, typename IListRewrites, typename IGetGrowingPermille,
         typename ITryWriteCandidate, typename ITryInlineCall, typename IListEvaluations, typename IListMerges,
         typename IMergeNodes, typename IGetHelpers, typename IPerturbHelperSynthesis, typename ITryCreateHelper,
         typename IPerturbSynthesis, typename IChooseOdds>
struct placed_model_perturber {
    placed_model_perturber(IChooseRoot& choose_root, ISetPlace& set_place, IListRewrites& list_rewrites,
                           IGetGrowingPermille& get_growing_permille, ITryWriteCandidate& try_write_candidate,
                           ITryInlineCall& try_inline_call, IListEvaluations& list_evaluations,
                           IListMerges& list_merges, IMergeNodes& merge_nodes, IGetHelpers& get_helpers,
                           IPerturbHelperSynthesis& perturb_helper_synthesis, ITryCreateHelper& try_create_helper,
                           IPerturbSynthesis& perturb_synthesis, IChooseOdds& choose_odds, size_t law_permille,
                           size_t helper_permille, size_t merge_permille, size_t reuse_permille);
    bool perturb_model(expression& model);
private:
    // The kinds of move, in the order they are offered.
    enum struct kind { nongrowing_law, growing_law, merge, reuse, create, synthesis };

    // Writes one of the given rewrites, or inlines the place's call when chosen past them; every way as likely.
    bool write_rewrite(std::vector<dag_rewrite>& rewrites, bool inlinable, expression& e, node_id id);
    IChooseRoot& choose_root_;
    ISetPlace& set_place_;
    IListRewrites& list_rewrites_;
    IGetGrowingPermille& get_growing_permille_;
    ITryWriteCandidate& try_write_candidate_;
    ITryInlineCall& try_inline_call_;
    IListEvaluations& list_evaluations_;
    IListMerges& list_merges_;
    IMergeNodes& merge_nodes_;
    IGetHelpers& get_helpers_;
    IPerturbHelperSynthesis& perturb_helper_synthesis_;
    ITryCreateHelper& try_create_helper_;
    IPerturbSynthesis& perturb_synthesis_;
    IChooseOdds& choose_odds_;
    size_t law_permille_;
    size_t helper_permille_;
    size_t merge_permille_;
    size_t reuse_permille_;
};

#define PLACED_MODEL_PERTURBER_TEMPLATE                                                                              \
    template<typename IChooseRoot, typename ISetPlace, typename IListRewrites, typename IGetGrowingPermille,         \
             typename ITryWriteCandidate, typename ITryInlineCall, typename IListEvaluations, typename IListMerges,   \
             typename IMergeNodes, typename IGetHelpers, typename IPerturbHelperSynthesis,                           \
             typename ITryCreateHelper, typename IPerturbSynthesis, typename IChooseOdds>
#define PLACED_MODEL_PERTURBER                                                                                       \
    placed_model_perturber<IChooseRoot, ISetPlace, IListRewrites, IGetGrowingPermille, ITryWriteCandidate,          \
                           ITryInlineCall, IListEvaluations, IListMerges, IMergeNodes, IGetHelpers,                  \
                           IPerturbHelperSynthesis, ITryCreateHelper, IPerturbSynthesis, IChooseOdds>

PLACED_MODEL_PERTURBER_TEMPLATE
PLACED_MODEL_PERTURBER::placed_model_perturber(
    IChooseRoot& choose_root, ISetPlace& set_place, IListRewrites& list_rewrites,
    IGetGrowingPermille& get_growing_permille, ITryWriteCandidate& try_write_candidate,
    ITryInlineCall& try_inline_call, IListEvaluations& list_evaluations, IListMerges& list_merges,
    IMergeNodes& merge_nodes, IGetHelpers& get_helpers, IPerturbHelperSynthesis& perturb_helper_synthesis,
    ITryCreateHelper& try_create_helper, IPerturbSynthesis& perturb_synthesis, IChooseOdds& choose_odds,
    size_t law_permille, size_t helper_permille, size_t merge_permille, size_t reuse_permille)
    : choose_root_(choose_root)
    , set_place_(set_place)
    , list_rewrites_(list_rewrites)
    , get_growing_permille_(get_growing_permille)
    , try_write_candidate_(try_write_candidate)
    , try_inline_call_(try_inline_call)
    , list_evaluations_(list_evaluations)
    , list_merges_(list_merges)
    , merge_nodes_(merge_nodes)
    , get_helpers_(get_helpers)
    , perturb_helper_synthesis_(perturb_helper_synthesis)
    , try_create_helper_(try_create_helper)
    , perturb_synthesis_(perturb_synthesis)
    , choose_odds_(choose_odds)
    , law_permille_(law_permille)
    , helper_permille_(helper_permille)
    , merge_permille_(merge_permille)
    , reuse_permille_(reuse_permille) {}

PLACED_MODEL_PERTURBER_TEMPLATE
bool PLACED_MODEL_PERTURBER::perturb_model(expression& model) {
    const size_t others = law_permille_ + helper_permille_ + merge_permille_;
    DEBUG_ASSERT(others <= 1000);
    DEBUG_ASSERT(reuse_permille_ <= 1000);
    const std::optional<std::pair<expression*, node_id>> place = choose_root_.choose_root();
    if (!place.has_value()) return false;
    expression& e = *place.value().first;
    const node_id id = place.value().second;
    set_place_.set_place(&e, id);
    dag_rewrites rewrites = list_rewrites_.list_rewrites(e, id);
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    const bool inlinable = call != nullptr && call->definition->expression != nullptr;
    const std::vector<std::pair<evaluation*, record*>> listed = list_evaluations_.list_evaluations(&e);
    std::vector<evaluation*> evaluations;
    for (const auto& [found, root] : listed)
        evaluations.push_back(found);
    const std::vector<dag_merge> merges = list_merges_.list_merges(e, id, evaluations);
    const bool has_helpers = !get_helpers_.get_helpers().empty();
    const size_t growing_permille = std::min<size_t>(1000, get_growing_permille_.get_growing_permille());
    const bool can_grow = !rewrites.growing.empty() || inlinable;
    const std::vector<size_t> odds{
        rewrites.nongrowing.empty() ? 0 : law_permille_ * (1000 - growing_permille),
        can_grow ? law_permille_ * growing_permille : 0,
        merges.empty() ? 0 : merge_permille_ * 1000,
        has_helpers ? helper_permille_ * reuse_permille_ : 0,
        helper_permille_ * (1000 - reuse_permille_),
        (1000 - others) * 1000};
    switch (static_cast<kind>(choose_odds_.choose_odds(odds))) {
    case kind::nongrowing_law: return write_rewrite(rewrites.nongrowing, false, e, id);
    case kind::growing_law: return write_rewrite(rewrites.growing, inlinable, e, id);
    case kind::merge: {
        const dag_merge& merge = merges[choose_odds_.choose_odds(std::vector<size_t>(merges.size(), 1))];
        merge_nodes_.merge_nodes(e, merge.usages, merge.partner, listed);
        return true;
    }
    case kind::reuse: return perturb_helper_synthesis_.perturb_synthesis(model);
    case kind::create: return try_create_helper_.try_create_helper(model);
    case kind::synthesis: return perturb_synthesis_.perturb_synthesis(model);
    }
    DEBUG_ASSERT(false);
    return false;
}

PLACED_MODEL_PERTURBER_TEMPLATE
bool PLACED_MODEL_PERTURBER::write_rewrite(std::vector<dag_rewrite>& rewrites, bool inlinable, expression& e,
                                           node_id id) {
    const size_t way_count = rewrites.size() + (inlinable ? 1 : 0);
    DEBUG_ASSERT(way_count > 0);
    const size_t chosen = choose_odds_.choose_odds(std::vector<size_t>(way_count, 1));
    if (chosen == rewrites.size()) return try_inline_call_.try_inline_call(e, id);
    dag_rewrite& written = rewrites[chosen];
    return try_write_candidate_.try_write_candidate(written.traced, written.usages, std::move(written.definition));
}

#undef PLACED_MODEL_PERTURBER_TEMPLATE
#undef PLACED_MODEL_PERTURBER

#endif
