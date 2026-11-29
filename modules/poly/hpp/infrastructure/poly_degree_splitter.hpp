#ifndef POLY_DEGREE_SPLITTER_HPP
#define POLY_DEGREE_SPLITTER_HPP

#include <cstdint>
#include <vector>
#include "value_objects/poly_polynomial.hpp"

// A polynomial read as a polynomial in one variable: the coefficients of that variable's powers, lowest degree first
// (up to its degree, at least the constant one), each a polynomial in the other variables.
struct poly_degree_splitter {
    std::vector<poly_polynomial> split_by_degree(const poly_polynomial& polynomial, uint32_t variable) const;
};

#endif
