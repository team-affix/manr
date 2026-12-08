#include "infrastructure/node_replacer.hpp"

#include <algorithm>
#include <variant>
#include "debug_assert.hpp"

void node_replacer::replace_node(expression& e, node_id replaced, node_id replacement) const {
    DEBUG_ASSERT(e.nodes.contains(replacement));
    if (e.root == replaced) {
        e.root = replacement;
        return;
    }
    for (auto& [id, parent] : e.nodes) {
        node::call* call = std::get_if<node::call>(&parent.content);
        if (call == nullptr || id == replacement) continue;
        const auto slot = std::find(call->children.begin(), call->children.end(), replaced);
        if (slot == call->children.end()) continue;
        *slot = replacement;
        return;
    }
    DEBUG_ASSERT(false);
}
