#ifndef ID_MAKER_HPP
#define ID_MAKER_HPP

#include "value_objects/node_id.hpp"

// Makes node IDs, each one new since the next ID was last set.
struct id_maker {
    id_maker();
    node_id make_id();
    node_id get_next_id() const;
    void set_next_id(node_id next);
private:
    node_id next_;
};

#endif
