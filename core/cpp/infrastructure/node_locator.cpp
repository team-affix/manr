#include "infrastructure/node_locator.hpp"

#include <variant>
#include "debug_assert.hpp"

const node* node_locator::locate(const node* e, const position& at) const {
    return locate_step(e, at.last.get());
}

const node* node_locator::locate_step(const node* e, const position::step* step) {
    if (step == nullptr) return e;
    const node* parent = locate_step(e, step->parent.get());
    const node::call* call = std::get_if<node::call>(&parent->content);
    DEBUG_ASSERT(call != nullptr && step->index < call->children.size());
    return call->children[step->index];
}
