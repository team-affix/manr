#ifndef EXPR_HASHER_HPP
#define EXPR_HASHER_HPP

#include <cstddef>
#include "value_objects/expr.hpp"

struct expr_hasher {
    size_t operator()(const expr& expression) const noexcept;

private:
    static constexpr size_t k_variable_tag = 1;
    static constexpr size_t k_functor_tag = 2;
    static constexpr size_t k_golden_ratio = 0x9e3779b9;
    static constexpr unsigned k_left_shift = 6;
    static constexpr unsigned k_right_shift = 2;

    static size_t hash_combine(size_t seed, size_t value) noexcept;
};

#endif
