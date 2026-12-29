#ifndef ID_MAKER_HPP
#define ID_MAKER_HPP

#include "value_objects/node_id.hpp"

// Makes node IDs: each is the next ID kept, which is then one more, so every ID is new since the next ID was last set.
template<typename IGetNextId, typename ISetNextId>
struct id_maker {
    id_maker(IGetNextId& get_next_id, ISetNextId& set_next_id);
    node_id make_id();
private:
    IGetNextId& get_next_id_;
    ISetNextId& set_next_id_;
};

#define ID_MAKER_TEMPLATE template<typename IGetNextId, typename ISetNextId>
#define ID_MAKER id_maker<IGetNextId, ISetNextId>

ID_MAKER_TEMPLATE
ID_MAKER::id_maker(IGetNextId& get_next_id, ISetNextId& set_next_id)
    : get_next_id_(get_next_id)
    , set_next_id_(set_next_id) {}

ID_MAKER_TEMPLATE
node_id ID_MAKER::make_id() {
    const node_id made = get_next_id_.get_next_id();
    set_next_id_.set_next_id(made + 1);
    return made;
}

#undef ID_MAKER_TEMPLATE
#undef ID_MAKER

#endif
