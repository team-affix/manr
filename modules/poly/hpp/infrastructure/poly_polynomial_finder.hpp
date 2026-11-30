#ifndef POLY_POLYNOMIAL_FINDER_HPP
#define POLY_POLYNOMIAL_FINDER_HPP

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <variant>
#include "value_objects/expr.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/poly_polynomial.hpp"
#include "value_objects/poly_symbols.hpp"

constexpr uint32_t k_poly_default_max_exponent = 64;

// The normal form of an expression, memoized per interned address. No normal form for an extension term, a functor
// outside the vocabulary, a non-literal exponent or one above `max_exponent`, or a result with too many terms.
template<typename IFindLiteralValue,
         typename IAddPolynomials,
         typename ISubtractPolynomials,
         typename IMultiplyPolynomials,
         typename IPowerPolynomial>
struct poly_polynomial_finder {
    poly_polynomial_finder(IFindLiteralValue& find_literal_value,
                           IAddPolynomials& add_polynomials,
                           ISubtractPolynomials& subtract_polynomials,
                           IMultiplyPolynomials& multiply_polynomials,
                           IPowerPolynomial& power_polynomial,
                           poly_symbols symbols,
                           uint32_t max_exponent = k_poly_default_max_exponent);
    std::optional<poly_polynomial> find_polynomial(const expr* e);
private:
    std::optional<poly_polynomial> expand(const expr* e);

    IFindLiteralValue& find_literal_value_;
    IAddPolynomials& add_polynomials_;
    ISubtractPolynomials& subtract_polynomials_;
    IMultiplyPolynomials& multiply_polynomials_;
    IPowerPolynomial& power_polynomial_;
    poly_symbols symbols_;
    uint32_t max_exponent_;
    std::unordered_map<const expr*, std::optional<poly_polynomial>> polynomials_;
};

#define POLY_POLYNOMIAL_FINDER_TEMPLATE                                                    \
    template<typename IFindLiteralValue, typename IAddPolynomials, typename ISubtractPolynomials, \
             typename IMultiplyPolynomials, typename IPowerPolynomial>
#define POLY_POLYNOMIAL_FINDER                                                                             \
    poly_polynomial_finder<IFindLiteralValue, IAddPolynomials, ISubtractPolynomials, IMultiplyPolynomials, \
                           IPowerPolynomial>

POLY_POLYNOMIAL_FINDER_TEMPLATE POLY_POLYNOMIAL_FINDER::poly_polynomial_finder(
    IFindLiteralValue& find_literal_value,
    IAddPolynomials& add_polynomials,
    ISubtractPolynomials& subtract_polynomials,
    IMultiplyPolynomials& multiply_polynomials,
    IPowerPolynomial& power_polynomial,
    poly_symbols symbols,
    uint32_t max_exponent)
    : find_literal_value_(find_literal_value)
    , add_polynomials_(add_polynomials)
    , subtract_polynomials_(subtract_polynomials)
    , multiply_polynomials_(multiply_polynomials)
    , power_polynomial_(power_polynomial)
    , symbols_(symbols)
    , max_exponent_(max_exponent)
    , polynomials_() {}

POLY_POLYNOMIAL_FINDER_TEMPLATE std::optional<poly_polynomial> POLY_POLYNOMIAL_FINDER::find_polynomial(const expr* e) {
    const auto found = polynomials_.find(e);
    if (found != polynomials_.end())
        return found->second;
    const std::optional<poly_polynomial> expanded = expand(e);
    polynomials_.emplace(e, expanded);
    return expanded;
}

POLY_POLYNOMIAL_FINDER_TEMPLATE std::optional<poly_polynomial> POLY_POLYNOMIAL_FINDER::expand(const expr* e) {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr)
        return std::nullopt;
    if (functor->args.empty()) {
        const std::optional<integer> value = find_literal_value_.find_value(e);
        poly_polynomial leaf;
        if (!value.has_value())
            leaf.terms.emplace(poly_monomial{.powers = {poly_power{.variable = functor->id, .exponent = 1}}}, 1);
        else if (value.value() != 0)
            leaf.terms.emplace(poly_monomial{}, value.value());
        return leaf;
    }
    if (functor->args.size() != 2)
        return std::nullopt;
    const std::optional<poly_polynomial> lhs = find_polynomial(functor->args[0]);
    if (!lhs.has_value())
        return std::nullopt;
    if (functor->id == symbols_.pow) {
        const std::optional<integer> exponent = find_literal_value_.find_value(functor->args[1]);
        const bool usable = exponent.has_value() && exponent.value() >= 0 && exponent.value() <= max_exponent_;
        if (!usable)
            return std::nullopt;
        return power_polynomial_.power(lhs.value(), exponent.value().convert_to<uint32_t>());
    }
    const std::optional<poly_polynomial> rhs = find_polynomial(functor->args[1]);
    if (!rhs.has_value())
        return std::nullopt;
    if (functor->id == symbols_.add)
        return add_polynomials_.add(lhs.value(), rhs.value());
    if (functor->id == symbols_.sub)
        return subtract_polynomials_.subtract(lhs.value(), rhs.value());
    if (functor->id == symbols_.mul)
        return multiply_polynomials_.multiply(lhs.value(), rhs.value());
    return std::nullopt;
}

#undef POLY_POLYNOMIAL_FINDER
#undef POLY_POLYNOMIAL_FINDER_TEMPLATE

#endif
