#ifndef POLY_QUOTIENT_FINDER_HPP
#define POLY_QUOTIENT_FINDER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include "value_objects/integer.hpp"
#include "value_objects/poly_default_max_terms.hpp"
#include "value_objects/poly_monomial.hpp"
#include "value_objects/poly_polynomial.hpp"

// The exact quotient, if `divisor` divides `dividend` over the integers: the dividend's leading term is divided by
// the divisor's, step by step, until nothing remains. Nothing when a leading term does not divide, or after more than
// `max_terms` steps.
template<typename IMultiplyPolynomials, typename ISubtractPolynomials>
struct poly_quotient_finder {
    poly_quotient_finder(IMultiplyPolynomials& multiply_polynomials,
                         ISubtractPolynomials& subtract_polynomials,
                         size_t max_terms = k_poly_default_max_terms);
    std::optional<poly_polynomial> find_quotient(const poly_polynomial& dividend, const poly_polynomial& divisor) const;
private:
    static std::optional<poly_monomial> divide_monomials(const poly_monomial& dividend, const poly_monomial& divisor);

    IMultiplyPolynomials& multiply_polynomials_;
    ISubtractPolynomials& subtract_polynomials_;
    size_t max_terms_;
};

#define POLY_QUOTIENT_FINDER_TEMPLATE template<typename IMultiplyPolynomials, typename ISubtractPolynomials>
#define POLY_QUOTIENT_FINDER          poly_quotient_finder<IMultiplyPolynomials, ISubtractPolynomials>

POLY_QUOTIENT_FINDER_TEMPLATE POLY_QUOTIENT_FINDER::poly_quotient_finder(IMultiplyPolynomials& multiply_polynomials,
                                                                         ISubtractPolynomials& subtract_polynomials,
                                                                         size_t max_terms)
    : multiply_polynomials_(multiply_polynomials)
    , subtract_polynomials_(subtract_polynomials)
    , max_terms_(max_terms) {}

POLY_QUOTIENT_FINDER_TEMPLATE std::optional<poly_polynomial> POLY_QUOTIENT_FINDER::find_quotient(
    const poly_polynomial& dividend, const poly_polynomial& divisor) const {
    if (divisor.terms.empty())
        return std::nullopt;
    const auto& [lead_monomial, lead_coefficient] = *divisor.terms.rbegin();
    poly_polynomial quotient;
    poly_polynomial remainder = dividend;
    // Each step removes the remainder's leading term, so the loop is bounded; the cap only guards blow-up.
    for (size_t step = 0; !remainder.terms.empty(); ++step) {
        if (step > max_terms_)
            return std::nullopt;
        const poly_monomial monomial = remainder.terms.rbegin()->first;
        const integer coefficient = remainder.terms.rbegin()->second;
        const bool divides = coefficient % lead_coefficient == 0;
        if (!divides)
            return std::nullopt;
        const std::optional<poly_monomial> factor = divide_monomials(monomial, lead_monomial);
        if (!factor.has_value())
            return std::nullopt;
        poly_polynomial step_term;
        step_term.terms.emplace(factor.value(), integer(coefficient / lead_coefficient));
        const std::optional<poly_polynomial> removed = multiply_polynomials_.multiply(step_term, divisor);
        if (!removed.has_value())
            return std::nullopt;
        const std::optional<poly_polynomial> next = subtract_polynomials_.subtract(remainder, removed.value());
        if (!next.has_value())
            return std::nullopt;
        remainder = next.value();
        quotient.terms.emplace(factor.value(), integer(coefficient / lead_coefficient));
    }
    return quotient;
}

// The monomial that times `divisor` makes `dividend`, if every power of the divisor is in the dividend.
POLY_QUOTIENT_FINDER_TEMPLATE std::optional<poly_monomial> POLY_QUOTIENT_FINDER::divide_monomials(
    const poly_monomial& dividend, const poly_monomial& divisor) {
    poly_monomial quotient;
    size_t divisor_position = 0;
    for (const poly_power& power : dividend.powers) {
        const bool divisor_left = divisor_position < divisor.powers.size();
        if (divisor_left && divisor.powers[divisor_position].variable < power.variable)
            return std::nullopt;
        const bool shared = divisor_left && divisor.powers[divisor_position].variable == power.variable;
        if (!shared) { quotient.powers.push_back(power); continue; }
        const uint32_t divisor_exponent = divisor.powers[divisor_position].exponent;
        if (divisor_exponent > power.exponent)
            return std::nullopt;
        if (divisor_exponent < power.exponent)
            quotient.powers.push_back(poly_power{.variable = power.variable,
                                                 .exponent = power.exponent - divisor_exponent});
        ++divisor_position;
    }
    if (divisor_position != divisor.powers.size())
        return std::nullopt;
    return quotient;
}

#undef POLY_QUOTIENT_FINDER
#undef POLY_QUOTIENT_FINDER_TEMPLATE

#endif
