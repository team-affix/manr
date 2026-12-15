#ifndef NODE_REPLACER_HPP
#define NODE_REPLACER_HPP

#include <algorithm>
#include <optional>
#include <variant>
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "debug_assert.hpp"

// Puts one node in another's slot: in its parent's children, or as a root. The parent is read from where what the model
// reaches is kept, never searched for, and the replacement takes it (a root has none). The replaced node stays in the
// expression until the caller erases it.
template<typename IGetParent, typename ISetParent, typename IEraseParent>
struct node_replacer {
    node_replacer(IGetParent& get_parent, ISetParent& set_parent, IEraseParent& erase_parent);
    void replace_node(expression& e, node_id replaced, node_id replacement) const;
private:
    IGetParent& get_parent_;
    ISetParent& set_parent_;
    IEraseParent& erase_parent_;
};

#define NODE_REPLACER_TEMPLATE template<typename IGetParent, typename ISetParent, typename IEraseParent>
#define NODE_REPLACER node_replacer<IGetParent, ISetParent, IEraseParent>

NODE_REPLACER_TEMPLATE
NODE_REPLACER::node_replacer(IGetParent& get_parent, ISetParent& set_parent, IEraseParent& erase_parent)
    : get_parent_(get_parent)
    , set_parent_(set_parent)
    , erase_parent_(erase_parent) {}

NODE_REPLACER_TEMPLATE
void NODE_REPLACER::replace_node(expression& e, node_id replaced, node_id replacement) const {
    DEBUG_ASSERT(e.nodes.contains(replacement));
    const std::optional<node_id> parent = get_parent_.get_parent(replaced);
    if (!parent.has_value()) {
        const auto root = std::find(e.roots.begin(), e.roots.end(), replaced);
        DEBUG_ASSERT(root != e.roots.end());
        *root = replacement;
        erase_parent_.erase_parent(replacement);
        return;
    }
    node::call& call = std::get<node::call>(e.nodes.at(parent.value()).content);
    const auto slot = std::find(call.children.begin(), call.children.end(), replaced);
    DEBUG_ASSERT(slot != call.children.end());
    *slot = replacement;
    set_parent_.set_parent(replacement, parent.value());
}

#undef NODE_REPLACER_TEMPLATE
#undef NODE_REPLACER

#endif
