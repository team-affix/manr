#ifndef NODE_COOLER_HPP
#define NODE_COOLER_HPP

#include <cstddef>
#include "value_objects/node_id.hpp"
#include "infrastructure/reach_store.hpp"

// Halves the heat of a node whose cut changed nothing, down to the least: a place tried in vain is tried less.
template<typename IGetHeat, typename ISetHeat>
struct node_cooler {
    node_cooler(IGetHeat& get_heat, ISetHeat& set_heat);
    void cool_node(node_id cooled);
private:
    IGetHeat& get_heat_;
    ISetHeat& set_heat_;
};

#define NODE_COOLER_TEMPLATE template<typename IGetHeat, typename ISetHeat>
#define NODE_COOLER node_cooler<IGetHeat, ISetHeat>

NODE_COOLER_TEMPLATE
NODE_COOLER::node_cooler(IGetHeat& get_heat, ISetHeat& set_heat)
    : get_heat_(get_heat)
    , set_heat_(set_heat) {}

NODE_COOLER_TEMPLATE
void NODE_COOLER::cool_node(node_id cooled) {
    const size_t heat = get_heat_.get_heat(cooled);
    const bool coolest = heat == k_core_min_heat;
    if (coolest) return;
    set_heat_.set_heat(cooled, heat / 2);
}

#undef NODE_COOLER_TEMPLATE
#undef NODE_COOLER

#endif
