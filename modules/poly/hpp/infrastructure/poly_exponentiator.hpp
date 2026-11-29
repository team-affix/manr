#ifndef POLY_EXPONENTIATOR_HPP
#define POLY_EXPONENTIATOR_HPP

#include <cstdint>
#include <optional>
#include "value_objects/poly_polynomial.hpp"

// A normal form raised to a non-negative integer power, by repeated multiplication from 1. Nothing when a
// multiplication has no result.
template<typename IMultiplyPolynomials>
struct poly_exponentiator {
    poly_exponentiator(IMultiplyPolynomials& multiply_polynomials);
    std::optional<poly_polynomial> power(const poly_polynomial& base, uint32_t exponent) const;
private:
    IMultiplyPolynomials& multiply_polynomials_;
};

#define POLY_EXPONENTIATOR_TEMPLATE template<typename IMultiplyPolynomials>
#define POLY_EXPONENTIATOR          poly_exponentiator<IMultiplyPolynomials>

POLY_EXPONENTIATOR_TEMPLATE POLY_EXPONENTIATOR::poly_exponentiator(IMultiplyPolynomials& multiply_polynomials)
    : multiply_polynomials_(multiply_polynomials) {}

POLY_EXPONENTIATOR_TEMPLATE std::optional<poly_polynomial> POLY_EXPONENTIATOR::power(const poly_polynomial& base,
                                                                                     uint32_t exponent) const {
    poly_polynomial result;
    result.terms.emplace(poly_monomial{}, 1);
    for (uint32_t step = 0; step < exponent; ++step) {
        const std::optional<poly_polynomial> next = multiply_polynomials_.multiply(result, base);
        if (!next.has_value())
            return std::nullopt;
        result = next.value();
    }
    return result;
}

#undef POLY_EXPONENTIATOR
#undef POLY_EXPONENTIATOR_TEMPLATE

#endif
