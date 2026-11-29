#include "infrastructure/poly_adder.hpp"

poly_adder::poly_adder(size_t max_terms)
    : max_terms_(max_terms) {}

std::optional<poly_polynomial> poly_adder::add(const poly_polynomial& lhs, const poly_polynomial& rhs) const {
    poly_polynomial sum = lhs;
    for (const auto& [monomial, coefficient] : rhs.terms) {
        integer& slot = sum.terms[monomial];
        slot += coefficient;
        if (slot == 0)
            sum.terms.erase(monomial);
    }
    if (sum.terms.size() > max_terms_)
        return std::nullopt;
    return sum;
}
