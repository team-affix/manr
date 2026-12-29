#ifndef ID_STORE_HPP
#define ID_STORE_HPP

#include "value_objects/node_id.hpp"

// The ID the next node made takes. It starts at 0.
struct id_store {
    id_store();
    node_id get_next_id() const;
    void set_next_id(node_id next_id);
private:
    node_id next_id_;
};

#endif
