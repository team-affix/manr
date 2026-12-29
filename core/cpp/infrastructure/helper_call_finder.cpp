#include "infrastructure/helper_call_finder.hpp"
#include <variant>

helper_call_finder::helper_call_finder() {}

const node::call* helper_call_finder::find_helper_call(const expression& e, node_id id) const {
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    if (call == nullptr || call->definition->expression == nullptr) return nullptr;
    return call;
}
