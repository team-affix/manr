#ifndef PLACED_MOVE_MAKER_HPP
#define PLACED_MOVE_MAKER_HPP

#include <cstddef>
#include <utility>
#include <vector>
#include "value_objects/dag_merge.hpp"
#include "value_objects/dag_rewrite.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/move_kind.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/placed_moves.hpp"
#include "debug_assert.hpp"

// Makes a move of one kind at a place of shared syntax, out of what can be made there. A law writes one of its
// rewrites, and a law that may grow the model inlines the place's call instead when that is chosen past them. A merge
// frees nodes and never adds one, so it is always made. Within a kind of law or of merge, each way is as likely;
// reuse, creation and cut replacement make their own choices. Returns whether the model changed.
template<typename ITryWriteCandidate, typename ITryInlineCall, typename IMergeNodes,
         typename IPerturbHelperSynthesis, typename ITryCreateHelper, typename IPerturbSynthesis, typename IChooseOdds>
struct placed_move_maker {
    placed_move_maker(ITryWriteCandidate& try_write_candidate, ITryInlineCall& try_inline_call,
                      IMergeNodes& merge_nodes, IPerturbHelperSynthesis& perturb_helper_synthesis,
                      ITryCreateHelper& try_create_helper, IPerturbSynthesis& perturb_synthesis,
                      IChooseOdds& choose_odds);
    bool make_move(move_kind kind, placed_moves& moves, expression& model, expression& e, node_id id);
private:
    // Writes one of the given rewrites, or inlines the place's call when chosen past them; every way as likely.
    bool write_rewrite(std::vector<dag_rewrite>& rewrites, bool inlinable, expression& e, node_id id);
    ITryWriteCandidate& try_write_candidate_;
    ITryInlineCall& try_inline_call_;
    IMergeNodes& merge_nodes_;
    IPerturbHelperSynthesis& perturb_helper_synthesis_;
    ITryCreateHelper& try_create_helper_;
    IPerturbSynthesis& perturb_synthesis_;
    IChooseOdds& choose_odds_;
};

#define PLACED_MOVE_MAKER_TEMPLATE                                                                                   \
    template<typename ITryWriteCandidate, typename ITryInlineCall, typename IMergeNodes,                            \
             typename IPerturbHelperSynthesis, typename ITryCreateHelper, typename IPerturbSynthesis,               \
             typename IChooseOdds>
#define PLACED_MOVE_MAKER                                                                                            \
    placed_move_maker<ITryWriteCandidate, ITryInlineCall, IMergeNodes, IPerturbHelperSynthesis, ITryCreateHelper,   \
                      IPerturbSynthesis, IChooseOdds>

PLACED_MOVE_MAKER_TEMPLATE
PLACED_MOVE_MAKER::placed_move_maker(ITryWriteCandidate& try_write_candidate, ITryInlineCall& try_inline_call,
                                     IMergeNodes& merge_nodes, IPerturbHelperSynthesis& perturb_helper_synthesis,
                                     ITryCreateHelper& try_create_helper, IPerturbSynthesis& perturb_synthesis,
                                     IChooseOdds& choose_odds)
    : try_write_candidate_(try_write_candidate)
    , try_inline_call_(try_inline_call)
    , merge_nodes_(merge_nodes)
    , perturb_helper_synthesis_(perturb_helper_synthesis)
    , try_create_helper_(try_create_helper)
    , perturb_synthesis_(perturb_synthesis)
    , choose_odds_(choose_odds) {}

PLACED_MOVE_MAKER_TEMPLATE
bool PLACED_MOVE_MAKER::make_move(move_kind kind, placed_moves& moves, expression& model, expression& e,
                                  node_id id) {
    switch (kind) {
    case move_kind::nongrowing_law: return write_rewrite(moves.rewrites.nongrowing, false, e, id);
    case move_kind::growing_law: return write_rewrite(moves.rewrites.growing, moves.inlinable, e, id);
    case move_kind::merge: {
        const dag_merge& merge = moves.merges[choose_odds_.choose_odds(std::vector<size_t>(moves.merges.size(), 1))];
        merge_nodes_.merge_nodes(e, merge.usages, merge.partner, moves.evaluations);
        return true;
    }
    case move_kind::reuse: return perturb_helper_synthesis_.perturb_synthesis(model);
    case move_kind::create: return try_create_helper_.try_create_helper(model);
    case move_kind::synthesis: return perturb_synthesis_.perturb_synthesis(model);
    }
    DEBUG_ASSERT(false);
    return false;
}

PLACED_MOVE_MAKER_TEMPLATE
bool PLACED_MOVE_MAKER::write_rewrite(std::vector<dag_rewrite>& rewrites, bool inlinable, expression& e,
                                      node_id id) {
    const size_t way_count = rewrites.size() + (inlinable ? 1 : 0);
    DEBUG_ASSERT(way_count > 0);
    const size_t chosen = choose_odds_.choose_odds(std::vector<size_t>(way_count, 1));
    if (chosen == rewrites.size()) return try_inline_call_.try_inline_call(e, id);
    dag_rewrite& written = rewrites[chosen];
    return try_write_candidate_.try_write_candidate(written.traced, written.usages, std::move(written.definition));
}

#undef PLACED_MOVE_MAKER_TEMPLATE
#undef PLACED_MOVE_MAKER

#endif
