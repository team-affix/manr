#ifndef POLY_MONOMIAL_EVALUATOR_HPP
#define POLY_MONOMIAL_EVALUATOR_HPP

#include <cstdint>
#include <vector>
#include "value_objects/integer.hpp"
#include "value_objects/poly_monomial.hpp"

// The value of a monomial with the i-th of `variables` bound to inputs[i]. Every variable of the monomial is one of
// them.
struct poly_monomial_evaluator {
    poly_monomial_evaluator(std::vector<uint32_t> variables);
    integer evaluate_monomial(const poly_monomial& monomial, const std::vector<integer>& inputs) const;
private:
    std::vector<uint32_t> variables_;
};

#endif
