#include "infrastructure/poly_division_screener.hpp"
#include <iterator>

poly_division_screener::poly_division_screener(size_t divisibility_points)
    : divisibility_points_(divisibility_points) {}

bool poly_division_screener::screen(const poly_polynomial& dividend, const poly_polynomial& divisor) const {
    for (size_t point = 0; point < divisibility_points_; ++point) {
        const integer at_divisor = evaluate(divisor, point);
        if (at_divisor == 0)
            continue;
        const bool divides = evaluate(dividend, point) % at_divisor == 0;
        if (!divides)
            return false;
    }
    return true;
}

integer poly_division_screener::evaluate(const poly_polynomial& polynomial, size_t point) const {
    integer sum = 0;
    for (const auto& [monomial, coefficient] : polynomial.terms) {
        integer term = coefficient;
        for (const poly_power& power : monomial.powers)
            term *= boost::multiprecision::pow(make_value(power.variable, point), power.exponent);
        sum += term;
    }
    return sum;
}

// Small values that differ across variables and points, so a wrong divisor rarely divides by coincidence.
integer poly_division_screener::make_value(uint32_t variable, size_t point) {
    static constexpr int64_t k_values[] = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37};
    static constexpr uint32_t k_variable_stride = 5;
    static constexpr size_t k_point_stride = 7;
    const bool even_point = point % 2 == 0;
    const integer value = k_values[(variable * k_variable_stride + point * k_point_stride) % std::size(k_values)];
    return even_point ? value : integer(-value);
}
