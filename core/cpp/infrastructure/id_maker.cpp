#include "infrastructure/id_maker.hpp"

id_maker::id_maker()
    : next_(0) {}

node_id id_maker::make_id() {
    return next_++;
}

node_id id_maker::get_next_id() const {
    return next_;
}

void id_maker::set_next_id(node_id next) {
    next_ = next;
}
