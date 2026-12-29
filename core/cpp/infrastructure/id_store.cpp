#include "infrastructure/id_store.hpp"

id_store::id_store()
    : next_id_(0) {}

node_id id_store::get_next_id() const {
    return next_id_;
}

void id_store::set_next_id(node_id next_id) {
    next_id_ = next_id;
}
