#include "infrastructure/poly_monomial_evaluator.hpp"
#include <algorithm>
#include <cstddef>
#include <utility>

poly_monomial_evaluator::poly_monomial_evaluator(std::vector<uint32_t> variables)
    : variables_(std::move(variables)) {}

integer poly_monomial_evaluator::evaluate_monomial(const poly_monomial& monomial,
                                                   const std::vector<integer>& inputs) const {
    integer value = 1;
    for (const poly_power& power : monomial.powers) {
        const size_t position = std::find(variables_.begin(), variables_.end(), power.variable) - variables_.begin();
        value *= boost::multiprecision::pow(inputs[position], power.exponent);
    }
    return value;
}
