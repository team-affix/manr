#ifndef POLY_GCD_FINDER_HPP
#define POLY_GCD_FINDER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>
#include "value_objects/integer.hpp"
#include "value_objects/poly_monomial.hpp"
#include "value_objects/poly_polynomial.hpp"
#include "value_objects/rational.hpp"

// The greatest common divisor of two nonzero polynomials, primitive (coefficients without a common factor) with a
// positive leading coefficient: 1 when they share no factor. In one variable by Euclid over the rationals; in
// several, recursively over a main variable (contents, then Euclid on primitive parts by pseudo-remainders).
// Nothing when an intermediate result has none (it would pass its `max_terms`).
template<typename IFindQuotient, typename IMultiplyPolynomials, typename ISubtractPolynomials,
         typename IMultiplyMonomials, typename ISplitByDegree>
struct poly_gcd_finder {
    poly_gcd_finder(IFindQuotient& find_quotient,
                    IMultiplyPolynomials& multiply_polynomials,
                    ISubtractPolynomials& subtract_polynomials,
                    IMultiplyMonomials& multiply_monomials,
                    ISplitByDegree& split_by_degree);
    std::optional<poly_polynomial> find_gcd(const poly_polynomial& lhs, const poly_polynomial& rhs) const;
private:
    std::optional<poly_polynomial> find_univariate_gcd(const poly_polynomial& lhs, const poly_polynomial& rhs) const;
    std::optional<poly_polynomial> find_content(const poly_polynomial& polynomial, uint32_t variable) const;
    std::optional<poly_polynomial> find_pseudo_remainder(const poly_polynomial& dividend,
                                                         const poly_polynomial& divisor,
                                                         uint32_t variable) const;
    static uint32_t measure_degree(const poly_polynomial& polynomial, uint32_t variable);
    static poly_polynomial make_primitive(const poly_polynomial& polynomial);

    IFindQuotient& find_quotient_;
    IMultiplyPolynomials& multiply_polynomials_;
    ISubtractPolynomials& subtract_polynomials_;
    IMultiplyMonomials& multiply_monomials_;
    ISplitByDegree& split_by_degree_;
};

#define POLY_GCD_FINDER_TEMPLATE                                                                     \
    template<typename IFindQuotient, typename IMultiplyPolynomials, typename ISubtractPolynomials, \
             typename IMultiplyMonomials, typename ISplitByDegree>
#define POLY_GCD_FINDER \
    poly_gcd_finder<IFindQuotient, IMultiplyPolynomials, ISubtractPolynomials, IMultiplyMonomials, ISplitByDegree>

POLY_GCD_FINDER_TEMPLATE POLY_GCD_FINDER::poly_gcd_finder(IFindQuotient& find_quotient,
                                                          IMultiplyPolynomials& multiply_polynomials,
                                                          ISubtractPolynomials& subtract_polynomials,
                                                          IMultiplyMonomials& multiply_monomials,
                                                          ISplitByDegree& split_by_degree)
    : find_quotient_(find_quotient)
    , multiply_polynomials_(multiply_polynomials)
    , subtract_polynomials_(subtract_polynomials)
    , multiply_monomials_(multiply_monomials)
    , split_by_degree_(split_by_degree) {}

POLY_GCD_FINDER_TEMPLATE std::optional<poly_polynomial> POLY_GCD_FINDER::find_gcd(const poly_polynomial& lhs,
                                                                                  const poly_polynomial& rhs) const {
    if (lhs.terms.empty() || rhs.terms.empty())
        return std::nullopt;
    std::set<uint32_t> variables;
    for (const poly_polynomial* side : {&lhs, &rhs})
        for (const auto& [monomial, coefficient] : side->terms)
            for (const poly_power& power : monomial.powers)
                variables.insert(power.variable);
    if (variables.size() <= 1)
        return find_univariate_gcd(lhs, rhs);
    // gcd = gcd(contents) * gcd(primitive parts), both over the main variable
    const uint32_t main_variable = *variables.rbegin();
    const std::optional<poly_polynomial> lhs_content = find_content(lhs, main_variable);
    const std::optional<poly_polynomial> rhs_content = find_content(rhs, main_variable);
    if (!lhs_content.has_value() || !rhs_content.has_value())
        return std::nullopt;
    const std::optional<poly_polynomial> common_content = find_gcd(lhs_content.value(), rhs_content.value());
    std::optional<poly_polynomial> larger = find_quotient_.find_quotient(lhs, lhs_content.value());
    std::optional<poly_polynomial> smaller = find_quotient_.find_quotient(rhs, rhs_content.value());
    if (!common_content.has_value() || !larger.has_value() || !smaller.has_value())
        return std::nullopt;
    if (measure_degree(larger.value(), main_variable) < measure_degree(smaller.value(), main_variable))
        std::swap(larger, smaller);
    // Euclid on primitive parts: larger, smaller <- smaller, pp(prem(larger, smaller)) until smaller is free of the
    // main variable
    while (measure_degree(smaller.value(), main_variable) > 0) {
        const std::optional<poly_polynomial> remainder =
            find_pseudo_remainder(larger.value(), smaller.value(), main_variable);
        if (!remainder.has_value())
            return std::nullopt;
        larger = smaller;
        if (remainder.value().terms.empty())
            break;
        const std::optional<poly_polynomial> content = find_content(remainder.value(), main_variable);
        if (!content.has_value())
            return std::nullopt;
        smaller = find_quotient_.find_quotient(remainder.value(), content.value());
        if (!smaller.has_value())
            return std::nullopt;
    }
    const bool coprime = measure_degree(smaller.value(), main_variable) == 0 && larger.value() != smaller.value();
    const poly_polynomial unit = poly_polynomial{.terms = {{poly_monomial{}, integer(1)}}};
    const std::optional<poly_polynomial> product =
        multiply_polynomials_.multiply(common_content.value(), coprime ? unit : larger.value());
    if (!product.has_value())
        return std::nullopt;
    return make_primitive(product.value());
}

// The content over `variable`: the gcd of the coefficients of its powers, each a polynomial in the other variables.
POLY_GCD_FINDER_TEMPLATE std::optional<poly_polynomial> POLY_GCD_FINDER::find_content(
    const poly_polynomial& polynomial, uint32_t variable) const {
    const std::vector<poly_polynomial> coefficients = split_by_degree_.split_by_degree(polynomial, variable);
    std::optional<poly_polynomial> content;
    for (const poly_polynomial& coefficient : coefficients) {
        if (coefficient.terms.empty())
            continue;
        content = content.has_value() ? find_gcd(content.value(), coefficient) : make_primitive(coefficient);
        if (!content.has_value())
            return std::nullopt;
    }
    return content;
}

// lc(divisor)^k * dividend reduced by divisor over `variable` until its degree there is below the divisor's
POLY_GCD_FINDER_TEMPLATE std::optional<poly_polynomial> POLY_GCD_FINDER::find_pseudo_remainder(
    const poly_polynomial& dividend, const poly_polynomial& divisor, uint32_t variable) const {
    const uint32_t divisor_degree = measure_degree(divisor, variable);
    const poly_polynomial leading = split_by_degree_.split_by_degree(divisor, variable)[divisor_degree];
    poly_polynomial remainder = dividend;
    while (!remainder.terms.empty() && measure_degree(remainder, variable) >= divisor_degree) {
        const uint32_t degree = measure_degree(remainder, variable);
        const std::vector<poly_polynomial> coefficients = split_by_degree_.split_by_degree(remainder, variable);
        poly_polynomial shifted;
        for (const auto& [monomial, coefficient] : coefficients[degree].terms) {
            poly_monomial raised = monomial;
            if (degree > divisor_degree)
                raised = multiply_monomials_.multiply_monomials(monomial, poly_monomial{.powers = {poly_power{
                    .variable = variable, .exponent = degree - divisor_degree}}});
            shifted.terms.emplace(raised, coefficient);
        }
        const std::optional<poly_polynomial> scaled = multiply_polynomials_.multiply(leading, remainder);
        const std::optional<poly_polynomial> removed = multiply_polynomials_.multiply(shifted, divisor);
        if (!scaled.has_value() || !removed.has_value())
            return std::nullopt;
        const std::optional<poly_polynomial> next = subtract_polynomials_.subtract(scaled.value(), removed.value());
        if (!next.has_value())
            return std::nullopt;
        remainder = next.value();
    }
    return remainder;
}

POLY_GCD_FINDER_TEMPLATE std::optional<poly_polynomial> POLY_GCD_FINDER::find_univariate_gcd(
    const poly_polynomial& lhs, const poly_polynomial& rhs) const {
    // dense coefficients over the rationals, lowest degree first, in the one variable both use
    std::optional<uint32_t> variable;
    std::vector<std::vector<rational>> dense(2);
    const poly_polynomial* sides[2] = {&lhs, &rhs};
    for (size_t side = 0; side < 2; ++side) {
        for (const auto& [monomial, coefficient] : sides[side]->terms) {
            if (monomial.powers.size() > 1)
                return std::nullopt;
            uint32_t degree = 0;
            if (monomial.powers.size() == 1) {
                const bool other = variable.has_value() && variable.value() != monomial.powers[0].variable;
                if (other)
                    return std::nullopt;
                variable = monomial.powers[0].variable;
                degree = monomial.powers[0].exponent;
            }
            if (dense[side].size() <= degree)
                dense[side].resize(degree + 1, rational(0));
            dense[side][degree] = rational(coefficient);
        }
    }
    // Euclid: larger, smaller <- smaller, larger mod smaller until smaller is 0
    std::vector<rational> larger = dense[0];
    std::vector<rational> smaller = dense[1];
    while (!smaller.empty()) {
        while (larger.size() >= smaller.size() && !larger.empty()) {
            const rational scale = larger.back() / smaller.back();
            const size_t shift = larger.size() - smaller.size();
            for (size_t degree = 0; degree < smaller.size(); ++degree)
                larger[shift + degree] -= scale * smaller[degree];
            while (!larger.empty() && larger.back() == 0)
                larger.pop_back();
        }
        std::swap(larger, smaller);
    }
    // the primitive integer multiple, leading coefficient positive
    integer common_denominator = 1;
    for (const rational& coefficient : larger)
        common_denominator = boost::multiprecision::lcm(common_denominator,
                                                        boost::multiprecision::denominator(coefficient));
    integer common_factor = 0;
    for (const rational& coefficient : larger)
        common_factor = boost::multiprecision::gcd(
            common_factor, boost::multiprecision::numerator(coefficient * rational(common_denominator)));
    if (larger.back() < 0)
        common_factor = -common_factor;
    poly_polynomial divisor;
    for (size_t degree = 0; degree < larger.size(); ++degree) {
        const rational scaled = larger[degree] * rational(common_denominator) / rational(common_factor);
        if (scaled == 0)
            continue;
        poly_monomial monomial;
        if (degree > 0)
            monomial.powers.push_back(poly_power{.variable = variable.value(),
                                                 .exponent = static_cast<uint32_t>(degree)});
        divisor.terms.emplace(monomial, boost::multiprecision::numerator(scaled));
    }
    return divisor;
}

// the exponent of `variable` in a polynomial: its largest power there
POLY_GCD_FINDER_TEMPLATE uint32_t POLY_GCD_FINDER::measure_degree(const poly_polynomial& polynomial,
                                                                  uint32_t variable) {
    uint32_t degree = 0;
    for (const auto& [monomial, coefficient] : polynomial.terms)
        for (const poly_power& power : monomial.powers)
            if (power.variable == variable && power.exponent > degree)
                degree = power.exponent;
    return degree;
}

// divided by the gcd of its coefficients, with a positive leading coefficient
POLY_GCD_FINDER_TEMPLATE poly_polynomial POLY_GCD_FINDER::make_primitive(const poly_polynomial& polynomial) {
    integer common_factor = 0;
    for (const auto& [monomial, coefficient] : polynomial.terms)
        common_factor = boost::multiprecision::gcd(common_factor, coefficient);
    if (common_factor == 0)
        return polynomial;
    if (polynomial.terms.rbegin()->second < 0)
        common_factor = -common_factor;
    poly_polynomial primitive;
    for (const auto& [monomial, coefficient] : polynomial.terms)
        primitive.terms.emplace(monomial, integer(coefficient / common_factor));
    return primitive;
}

#undef POLY_GCD_FINDER
#undef POLY_GCD_FINDER_TEMPLATE

#endif
