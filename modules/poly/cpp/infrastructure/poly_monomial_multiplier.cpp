#include "infrastructure/poly_monomial_multiplier.hpp"
#include <cstddef>

poly_monomial poly_monomial_multiplier::multiply_monomials(const poly_monomial& lhs, const poly_monomial& rhs) const {
    poly_monomial product;
    size_t lhs_position = 0;
    size_t rhs_position = 0;
    while (lhs_position < lhs.powers.size() || rhs_position < rhs.powers.size()) {
        const bool take_lhs = rhs_position == rhs.powers.size()
            || (lhs_position < lhs.powers.size()
                && lhs.powers[lhs_position].variable < rhs.powers[rhs_position].variable);
        const bool take_rhs = lhs_position == lhs.powers.size()
            || (rhs_position < rhs.powers.size()
                && rhs.powers[rhs_position].variable < lhs.powers[lhs_position].variable);
        if (take_lhs) { product.powers.push_back(lhs.powers[lhs_position++]); continue; }
        if (take_rhs) { product.powers.push_back(rhs.powers[rhs_position++]); continue; }
        product.powers.push_back(poly_power{
            .variable = lhs.powers[lhs_position].variable,
            .exponent = lhs.powers[lhs_position].exponent + rhs.powers[rhs_position].exponent});
        ++lhs_position;
        ++rhs_position;
    }
    return product;
}
