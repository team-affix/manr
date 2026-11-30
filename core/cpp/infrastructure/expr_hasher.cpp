#include "infrastructure/expr_hasher.hpp"

#include <functional>
#include <variant>

size_t expr_hasher::operator()(const expr& expression) const noexcept {
    if (const expr::var* variable = std::get_if<expr::var>(&expression.content)) {
        const size_t seed = std::hash<uint32_t>{}(variable->index);
        return hash_combine(seed, k_variable_tag);
    }

    const expr::functor& functor = std::get<expr::functor>(expression.content);
    size_t seed = std::hash<uint32_t>{}(functor.id);
    seed = hash_combine(seed, std::hash<size_t>{}(functor.args.size()));
    for (const expr* arg : functor.args)
        seed = hash_combine(seed, std::hash<const expr*>{}(arg));
    return hash_combine(seed, k_functor_tag);
}

size_t expr_hasher::hash_combine(size_t seed, size_t value) noexcept {
    return seed ^ (value + k_golden_ratio + (seed << k_left_shift) + (seed >> k_right_shift));
}
