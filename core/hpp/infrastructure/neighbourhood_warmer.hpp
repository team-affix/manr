#ifndef NEIGHBOURHOOD_WARMER_HPP
#define NEIGHBOURHOOD_WARMER_HPP

#include <cstddef>
#include <optional>
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"
#include "infrastructure/reach_store.hpp"

// How many levels above a written node are warmed, unless the caller says otherwise: as deep as a cut grows.
inline constexpr size_t k_core_default_warm_depth = 6;

// Gives a node just written, and the nodes up to some levels above it, the most heat: a change makes more change
// likely near it, and a cut rooted above it may take it in. In an expression the model does not reach nothing is
// listed, so nothing is warmed.
template<typename IGetCallers, typename IGetParent, typename ISetHeat>
struct neighbourhood_warmer {
    neighbourhood_warmer(IGetCallers& get_callers, IGetParent& get_parent, ISetHeat& set_heat,
                         size_t depth = k_core_default_warm_depth);
    void warm_neighbourhood(const expression& e, node_id written);
private:
    IGetCallers& get_callers_;
    IGetParent& get_parent_;
    ISetHeat& set_heat_;
    size_t depth_;
};

#define NEIGHBOURHOOD_WARMER_TEMPLATE template<typename IGetCallers, typename IGetParent, typename ISetHeat>
#define NEIGHBOURHOOD_WARMER neighbourhood_warmer<IGetCallers, IGetParent, ISetHeat>

NEIGHBOURHOOD_WARMER_TEMPLATE
NEIGHBOURHOOD_WARMER::neighbourhood_warmer(IGetCallers& get_callers, IGetParent& get_parent, ISetHeat& set_heat,
                                           size_t depth)
    : get_callers_(get_callers)
    , get_parent_(get_parent)
    , set_heat_(set_heat)
    , depth_(depth) {}

NEIGHBOURHOOD_WARMER_TEMPLATE
void NEIGHBOURHOOD_WARMER::warm_neighbourhood(const expression& e, node_id written) {
    if (get_callers_.get_callers(&e) == 0) return;
    std::optional<node_id> warmed = written;
    for (size_t level = 0; level <= depth_ && warmed.has_value(); ++level) {
        set_heat_.set_heat(warmed.value(), k_core_max_heat);
        warmed = get_parent_.get_parent(warmed.value());
    }
}

#undef NEIGHBOURHOOD_WARMER_TEMPLATE
#undef NEIGHBOURHOOD_WARMER

#endif
