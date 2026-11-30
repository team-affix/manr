#include "infrastructure/expr_hasher.hpp"

#include <functional>

size_t expr_hasher::operator()(const expr& expression) const noexcept {
    size_t seed = std::hash<uint32_t>{}(expression.id);
    seed = hash_combine(seed, std::hash<size_t>{}(expression.args.size()));
    for (const expr* arg : expression.args)
        seed = hash_combine(seed, std::hash<const expr*>{}(arg));
    return seed;
}

size_t expr_hasher::hash_combine(size_t seed, size_t value) noexcept {
    return seed ^ (value + k_golden_ratio + (seed << k_left_shift) + (seed >> k_right_shift));
}
