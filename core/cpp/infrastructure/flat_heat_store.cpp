#include "infrastructure/flat_heat_store.hpp"
#include "infrastructure/reach_store.hpp"

size_t flat_heat_store::get_heat(node_id) const {
    return k_core_max_heat;
}
