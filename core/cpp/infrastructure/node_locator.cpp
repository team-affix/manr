#include "infrastructure/node_locator.hpp"

#include <variant>
#include "debug_assert.hpp"

const node* node_locator::locate(const node* e, const position& at) const {
    const node* found = e;
    for (const size_t step : at.steps) {
        const node::call* call = std::get_if<node::call>(&found->content);
        DEBUG_ASSERT(call != nullptr && step < call->children.size());
        found = call->children[step];
    }
    return found;
}
