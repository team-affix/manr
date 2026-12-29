#ifndef PLACED_CUT_MAKER_HPP
#define PLACED_CUT_MAKER_HPP

#include <optional>
#include "value_objects/dag_cut.hpp"
#include "value_objects/expression.hpp"

// Makes a cut of shared syntax rooted at the place of the move being made, grown from there.
template<typename IGetPlace, typename IGrowCut>
struct placed_cut_maker {
    placed_cut_maker(IGetPlace& get_place, IGrowCut& grow_cut);
    std::optional<dag_cut> make_cut(expression& model);
private:
    IGetPlace& get_place_;
    IGrowCut& grow_cut_;
};

#define PLACED_CUT_MAKER_TEMPLATE template<typename IGetPlace, typename IGrowCut>
#define PLACED_CUT_MAKER placed_cut_maker<IGetPlace, IGrowCut>

PLACED_CUT_MAKER_TEMPLATE
PLACED_CUT_MAKER::placed_cut_maker(IGetPlace& get_place, IGrowCut& grow_cut)
    : get_place_(get_place)
    , grow_cut_(grow_cut) {}

PLACED_CUT_MAKER_TEMPLATE
std::optional<dag_cut> PLACED_CUT_MAKER::make_cut(expression&) {
    const auto [e, id] = get_place_.get_place();
    return grow_cut_.grow_cut(*e, id);
}

#undef PLACED_CUT_MAKER_TEMPLATE
#undef PLACED_CUT_MAKER

#endif
