#ifndef POLY_RENDER_COST_MEASURER_HPP
#define POLY_RENDER_COST_MEASURER_HPP

#include <cstddef>
#include "value_objects/poly_monomial.hpp"
#include "value_objects/poly_polynomial.hpp"

// The node count of what `poly_renderer::render` builds from a normal form, without building it.
struct poly_render_cost_measurer {
    size_t measure_cost(const poly_polynomial& polynomial) const;
private:
    static size_t measure_term_cost(const poly_monomial& monomial, bool unit_coefficient);

    static constexpr size_t k_power_cost = 3;    // `pow(x, n)`: the functor, the variable and the exponent
};

#endif
