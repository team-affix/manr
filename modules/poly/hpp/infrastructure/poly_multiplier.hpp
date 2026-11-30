#ifndef POLY_MULTIPLIER_HPP
#define POLY_MULTIPLIER_HPP

#include <cstddef>
#include <optional>
#include "value_objects/poly_default_max_terms.hpp"
#include "value_objects/poly_polynomial.hpp"

// The exact product of two normal forms, term by term. Nothing when it would have more than `max_terms` terms (or
// passes four times that before cancelling), so a caller can always fall back to leaving an expression unexpanded.
template<typename IMultiplyMonomials>
struct poly_multiplier {
    poly_multiplier(IMultiplyMonomials& multiply_monomials, size_t max_terms = k_poly_default_max_terms);
    std::optional<poly_polynomial> multiply(const poly_polynomial& lhs, const poly_polynomial& rhs) const;
private:
    // how many times `max_terms` the product may pass before cancelling
    static constexpr size_t k_max_growth = 4;

    IMultiplyMonomials& multiply_monomials_;
    size_t max_terms_;
};

#define POLY_MULTIPLIER_TEMPLATE template<typename IMultiplyMonomials>
#define POLY_MULTIPLIER          poly_multiplier<IMultiplyMonomials>

POLY_MULTIPLIER_TEMPLATE POLY_MULTIPLIER::poly_multiplier(IMultiplyMonomials& multiply_monomials, size_t max_terms)
    : multiply_monomials_(multiply_monomials)
    , max_terms_(max_terms) {}

POLY_MULTIPLIER_TEMPLATE std::optional<poly_polynomial> POLY_MULTIPLIER::multiply(const poly_polynomial& lhs,
                                                                                  const poly_polynomial& rhs) const {
    poly_polynomial product;
    for (const auto& [lhs_monomial, lhs_coefficient] : lhs.terms) {
        for (const auto& [rhs_monomial, rhs_coefficient] : rhs.terms)
            product.terms[multiply_monomials_.multiply_monomials(lhs_monomial, rhs_monomial)]
                += lhs_coefficient * rhs_coefficient;
        if (product.terms.size() > max_terms_ * k_max_growth)
            return std::nullopt;
    }
    for (auto term = product.terms.begin(); term != product.terms.end();) {
        if (term->second == 0) { term = product.terms.erase(term); continue; }
        ++term;
    }
    if (product.terms.size() > max_terms_)
        return std::nullopt;
    return product;
}

#undef POLY_MULTIPLIER
#undef POLY_MULTIPLIER_TEMPLATE

#endif
