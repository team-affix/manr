#include "infrastructure/poly_monomial_comparer.hpp"
#include <cstddef>
#include <cstdint>

bool poly_monomial_comparer::operator()(const poly_monomial& lhs, const poly_monomial& rhs) const {
    uint64_t lhs_degree = 0;
    uint64_t rhs_degree = 0;
    for (const poly_power& power : lhs.powers)
        lhs_degree += power.exponent;
    for (const poly_power& power : rhs.powers)
        rhs_degree += power.exponent;
    if (lhs_degree != rhs_degree)
        return lhs_degree < rhs_degree;
    size_t lhs_position = 0;
    size_t rhs_position = 0;
    while (lhs_position < lhs.powers.size() && rhs_position < rhs.powers.size()) {
        const poly_power& lhs_power = lhs.powers[lhs_position];
        const poly_power& rhs_power = rhs.powers[rhs_position];
        if (lhs_power.variable < rhs_power.variable)
            return false;
        if (rhs_power.variable < lhs_power.variable)
            return true;
        if (lhs_power.exponent != rhs_power.exponent)
            return lhs_power.exponent < rhs_power.exponent;
        ++lhs_position;
        ++rhs_position;
    }
    return lhs_position == lhs.powers.size() && rhs_position < rhs.powers.size();
}
