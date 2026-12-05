#include "infrastructure/node_locator.hpp"

#include <variant>
#include "debug_assert.hpp"

const node* node_locator::locate(const node* e, const std::shared_ptr<const node_position>& at) const {
    return locate_position(e, at.get());
}

const node* node_locator::locate_position(const node* e, const node_position* at) {
    if (at == nullptr) return e;
    const node* parent = locate_position(e, at->parent.get());
    const node::call* call = std::get_if<node::call>(&parent->content);
    DEBUG_ASSERT(call != nullptr && at->child_index < call->children.size());
    return call->children[at->child_index];
}
