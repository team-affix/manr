#include "infrastructure/id_maker.hpp"

id_maker::id_maker()
    : next_(0) {}

node_id id_maker::make_id() {
    return next_++;
}
