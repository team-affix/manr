#ifndef ID_MAKER_HPP
#define ID_MAKER_HPP

#include "value_objects/node_id.hpp"

// Makes node IDs, each one new.
struct id_maker {
    id_maker();
    node_id make_id();
private:
    node_id next_;
};

#endif
