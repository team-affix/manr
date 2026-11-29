#include "infrastructure/poly_degree_splitter.hpp"

std::vector<poly_polynomial> poly_degree_splitter::split_by_degree(const poly_polynomial& polynomial,
                                                                   uint32_t variable) const {
    std::vector<poly_polynomial> by_degree(1);
    for (const auto& [monomial, coefficient] : polynomial.terms) {
        poly_monomial rest;
        uint32_t degree = 0;
        for (const poly_power& power : monomial.powers) {
            if (power.variable == variable) {
                degree = power.exponent;
                continue;
            }
            rest.powers.push_back(power);
        }
        if (by_degree.size() <= degree)
            by_degree.resize(degree + 1);
        by_degree[degree].terms.emplace(rest, coefficient);
    }
    return by_degree;
}
