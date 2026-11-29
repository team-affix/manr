#ifndef POLY_POLYNOMIAL_EVALUATOR_HPP
#define POLY_POLYNOMIAL_EVALUATOR_HPP

#include <vector>
#include "value_objects/integer.hpp"
#include "value_objects/poly_polynomial.hpp"

// The value of a normal form at the inputs: the sum of each term's coefficient times its monomial's value there.
template<typename IEvaluateMonomial>
struct poly_polynomial_evaluator {
    poly_polynomial_evaluator(IEvaluateMonomial& evaluate_monomial);
    integer evaluate(const poly_polynomial& polynomial, const std::vector<integer>& inputs) const;
private:
    IEvaluateMonomial& evaluate_monomial_;
};

#define POLY_POLYNOMIAL_EVALUATOR_TEMPLATE template<typename IEvaluateMonomial>
#define POLY_POLYNOMIAL_EVALUATOR          poly_polynomial_evaluator<IEvaluateMonomial>

POLY_POLYNOMIAL_EVALUATOR_TEMPLATE POLY_POLYNOMIAL_EVALUATOR::poly_polynomial_evaluator(
    IEvaluateMonomial& evaluate_monomial)
    : evaluate_monomial_(evaluate_monomial) {}

POLY_POLYNOMIAL_EVALUATOR_TEMPLATE integer POLY_POLYNOMIAL_EVALUATOR::evaluate(
    const poly_polynomial& polynomial, const std::vector<integer>& inputs) const {
    integer sum = 0;
    for (const auto& [monomial, coefficient] : polynomial.terms)
        sum += coefficient * evaluate_monomial_.evaluate_monomial(monomial, inputs);
    return sum;
}

#undef POLY_POLYNOMIAL_EVALUATOR
#undef POLY_POLYNOMIAL_EVALUATOR_TEMPLATE

#endif
