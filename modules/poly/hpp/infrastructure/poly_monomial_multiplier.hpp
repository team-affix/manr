#ifndef POLY_MONOMIAL_MULTIPLIER_HPP
#define POLY_MONOMIAL_MULTIPLIER_HPP

#include "value_objects/poly_monomial.hpp"

// The product of two monomials: their powers merged in variable order, exponents of a shared variable added.
struct poly_monomial_multiplier {
    poly_monomial multiply_monomials(const poly_monomial& lhs, const poly_monomial& rhs) const;
};

#endif
