#include "infrastructure/poly_subtractor.hpp"

poly_subtractor::poly_subtractor(size_t max_terms)
    : max_terms_(max_terms) {}

std::optional<poly_polynomial> poly_subtractor::subtract(const poly_polynomial& lhs, const poly_polynomial& rhs) const {
    poly_polynomial difference = lhs;
    for (const auto& [monomial, coefficient] : rhs.terms) {
        integer& slot = difference.terms[monomial];
        slot -= coefficient;
        if (slot == 0)
            difference.terms.erase(monomial);
    }
    if (difference.terms.size() > max_terms_)
        return std::nullopt;
    return difference;
}
