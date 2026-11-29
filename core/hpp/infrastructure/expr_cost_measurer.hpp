#ifndef EXPR_COST_MEASURER_HPP
#define EXPR_COST_MEASURER_HPP

#include <cstddef>
#include <unordered_map>
#include "value_objects/expr.hpp"

// Descriptive complexity of an expression: its node count, counting a shared subterm once per occurrence.
// Memoized per interned address.
struct expr_cost_measurer {
    size_t measure_cost(const expr* e);
private:
    std::unordered_map<const expr*, size_t> costs_;
};

#endif
