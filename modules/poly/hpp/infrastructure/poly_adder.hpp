#ifndef POLY_ADDER_HPP
#define POLY_ADDER_HPP

#include <cstddef>
#include <optional>
#include "value_objects/poly_default_max_terms.hpp"
#include "value_objects/poly_polynomial.hpp"

// The exact sum of two normal forms. Nothing when it would have more than `max_terms` terms, so a caller can always
// fall back to leaving an expression unexpanded.
struct poly_adder {
    poly_adder(size_t max_terms = k_poly_default_max_terms);
    std::optional<poly_polynomial> add(const poly_polynomial& lhs, const poly_polynomial& rhs) const;
private:
    size_t max_terms_;
};

#endif
