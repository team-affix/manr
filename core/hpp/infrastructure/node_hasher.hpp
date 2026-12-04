#ifndef NODE_HASHER_HPP
#define NODE_HASHER_HPP

#include <cstddef>
#include "value_objects/node.hpp"

// Hashes one node from its own fields: a param's index, or a call's definition address and child addresses. Children
// are hashed by address, so it serves a pool whose children are already interned.
struct node_hasher {
    size_t operator()(const node& e) const noexcept;
private:
    static constexpr size_t k_param_tag = 1;
    static constexpr size_t k_call_tag = 2;
    static constexpr size_t k_golden_ratio = 0x9e3779b9;
    static constexpr unsigned k_left_shift = 6;
    static constexpr unsigned k_right_shift = 2;

    static size_t hash_combine(size_t seed, size_t value) noexcept;
};

#endif
