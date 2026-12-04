#include "infrastructure/node_hasher.hpp"

#include <functional>
#include <variant>

size_t node_hasher::operator()(const node& e) const noexcept {
    if (const node::param* param = std::get_if<node::param>(&e.content)) {
        const size_t seed = std::hash<size_t>{}(param->index);
        return hash_combine(seed, k_param_tag);
    }

    const node::call& call = std::get<node::call>(e.content);
    size_t seed = std::hash<const function_definition*>{}(call.definition);
    seed = hash_combine(seed, std::hash<size_t>{}(call.children.size()));
    for (const node* child : call.children)
        seed = hash_combine(seed, std::hash<const node*>{}(child));
    return hash_combine(seed, k_call_tag);
}

size_t node_hasher::hash_combine(size_t seed, size_t value) noexcept {
    return seed ^ (value + k_golden_ratio + (seed << k_left_shift) + (seed >> k_right_shift));
}
