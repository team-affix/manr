#ifndef POLY_SUBTRACTOR_HPP
#define POLY_SUBTRACTOR_HPP

#include <cstddef>
#include <optional>
#include "value_objects/poly_default_max_terms.hpp"
#include "value_objects/poly_polynomial.hpp"

// The exact difference of two normal forms. Nothing when it would have more than `max_terms` terms, so a caller can
// always fall back to leaving an expression unexpanded.
struct poly_subtractor {
    poly_subtractor(size_t max_terms = k_poly_default_max_terms);
    std::optional<poly_polynomial> subtract(const poly_polynomial& lhs, const poly_polynomial& rhs) const;
private:
    size_t max_terms_;
};

#endif
