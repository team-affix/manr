#include "infrastructure/poly_render_cost_measurer.hpp"
#include "value_objects/integer.hpp"

size_t poly_render_cost_measurer::measure_cost(const poly_polynomial& polynomial) const {
    if (polynomial.terms.empty())
        return 1;
    size_t cost = polynomial.terms.size() - 1;
    for (auto term = polynomial.terms.rbegin(); term != polynomial.terms.rend(); ++term) {
        const bool leading = term == polynomial.terms.rbegin();
        const bool unit = leading ? term->second == 1 : boost::multiprecision::abs(term->second) == 1;
        cost += measure_term_cost(term->first, unit);
    }
    return cost;
}

// Mirrors `poly_renderer::render_term`: a literal unless the coefficient is a bare 1, each factor 1 node (or 3 for
// `pow`), and one `mul` joining each factor after the first.
size_t poly_render_cost_measurer::measure_term_cost(const poly_monomial& monomial, bool unit_coefficient) {
    const bool bare = unit_coefficient && !monomial.powers.empty();
    size_t cost = bare ? 0 : 1;
    for (const poly_power& power : monomial.powers)
        cost += power.exponent == 1 ? 1 : k_power_cost;
    const size_t factors = monomial.powers.size() + (bare ? 0 : 1);
    return cost + (factors > 0 ? factors - 1 : 0);
}
