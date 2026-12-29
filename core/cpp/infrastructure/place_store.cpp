#include "infrastructure/place_store.hpp"

place_store::place_store()
    : expression_(nullptr)
    , id_(0) {}

void place_store::set_place(expression* e, node_id id) {
    expression_ = e;
    id_ = id;
}

std::pair<expression*, node_id> place_store::get_place() const {
    return {expression_, id_};
}
