#include "infrastructure/node_id_maker.hpp"

node_id_maker::node_id_maker()
    : next_(0) {}

node_id node_id_maker::make_node_id() {
    return next_++;
}
