#ifndef INTEGER_MULTIPLY_CALLABLE_HPP
#define INTEGER_MULTIPLY_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The most bits a product may have: past it, a loop that squares would build numbers no step budget bounds.
inline constexpr size_t k_integer_max_product_bits = 4096;

// The callable of `multiply`: the product of two integers. A product past the size limit is refused: it throws an
// `evaluation_failure`, as running out of steps does.
struct integer_multiply_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
