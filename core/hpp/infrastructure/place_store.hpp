#ifndef PLACE_STORE_HPP
#define PLACE_STORE_HPP

#include <utility>
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// The place the move being made is made at: a node of the model or of one of its helpers.
struct place_store {
    place_store();
    void set_place(expression* e, node_id id);
    std::pair<expression*, node_id> get_place() const;
private:
    expression* expression_;
    node_id id_;
};

#endif
