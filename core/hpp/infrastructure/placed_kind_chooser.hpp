#ifndef PLACED_KIND_CHOOSER_HPP
#define PLACED_KIND_CHOOSER_HPP

#include <algorithm>
#include <cstddef>
#include <vector>
#include "value_objects/move_kind.hpp"
#include "value_objects/placed_moves.hpp"
#include "debug_assert.hpp"

// Chooses the kind of move made at a place, with the odds in thousandths that the caller gives, each kind offered only
// if it can be made there: a law that never grows the model, if one can be written there; a law that may, or inlining
// the place's call, if one can be written there or the place calls a helper; a merge, if the place has one; reusing a
// helper, if there is one; creating a helper; and cut replacement, which takes the odds the others leave. Laws grow
// the model with the odds in thousandths of the growing store, and helpers are reused rather than created with the
// odds the caller gives.
template<typename IGetGrowingPermille, typename IChooseOdds>
struct placed_kind_chooser {
    placed_kind_chooser(IGetGrowingPermille& get_growing_permille, IChooseOdds& choose_odds, size_t law_permille,
                        size_t helper_permille, size_t merge_permille, size_t reuse_permille);
    move_kind choose_kind(const placed_moves& moves);
private:
    IGetGrowingPermille& get_growing_permille_;
    IChooseOdds& choose_odds_;
    size_t law_permille_;
    size_t helper_permille_;
    size_t merge_permille_;
    size_t reuse_permille_;
};

#define PLACED_KIND_CHOOSER_TEMPLATE template<typename IGetGrowingPermille, typename IChooseOdds>
#define PLACED_KIND_CHOOSER placed_kind_chooser<IGetGrowingPermille, IChooseOdds>

PLACED_KIND_CHOOSER_TEMPLATE
PLACED_KIND_CHOOSER::placed_kind_chooser(IGetGrowingPermille& get_growing_permille, IChooseOdds& choose_odds,
                                         size_t law_permille, size_t helper_permille, size_t merge_permille,
                                         size_t reuse_permille)
    : get_growing_permille_(get_growing_permille)
    , choose_odds_(choose_odds)
    , law_permille_(law_permille)
    , helper_permille_(helper_permille)
    , merge_permille_(merge_permille)
    , reuse_permille_(reuse_permille) {}

PLACED_KIND_CHOOSER_TEMPLATE
move_kind PLACED_KIND_CHOOSER::choose_kind(const placed_moves& moves) {
    const size_t others = law_permille_ + helper_permille_ + merge_permille_;
    DEBUG_ASSERT(others <= 1000);
    DEBUG_ASSERT(reuse_permille_ <= 1000);
    const size_t growing_permille = std::min<size_t>(1000, get_growing_permille_.get_growing_permille());
    const bool can_grow = !moves.rewrites.growing.empty() || moves.inlinable;
    const std::vector<size_t> odds{
        moves.rewrites.nongrowing.empty() ? 0 : law_permille_ * (1000 - growing_permille),
        can_grow ? law_permille_ * growing_permille : 0,
        moves.merges.empty() ? 0 : merge_permille_ * 1000,
        moves.reusable ? helper_permille_ * reuse_permille_ : 0,
        helper_permille_ * (1000 - reuse_permille_),
        (1000 - others) * 1000};
    return static_cast<move_kind>(choose_odds_.choose_odds(odds));
}

#undef PLACED_KIND_CHOOSER_TEMPLATE
#undef PLACED_KIND_CHOOSER

#endif
