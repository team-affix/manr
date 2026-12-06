#ifndef NODE_ID_MAKER_HPP
#define NODE_ID_MAKER_HPP

#include "value_objects/node_id.hpp"

// Makes node IDs, each one new.
struct node_id_maker {
    node_id_maker();
    node_id make_node_id();
private:
    node_id next_;
};

#endif
