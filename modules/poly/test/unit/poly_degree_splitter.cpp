#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/poly_degree_splitter.hpp"

namespace {

struct PolyDegreeSplitterTest : ::testing::Test {
    poly_monomial one{};
    poly_monomial x{.powers = {poly_power{.variable = 1, .exponent = 1}}};
    poly_monomial x_cubed{.powers = {poly_power{.variable = 1, .exponent = 3}}};
    poly_monomial y{.powers = {poly_power{.variable = 2, .exponent = 1}}};
    poly_monomial x_cubed_y{.powers = {poly_power{.variable = 1, .exponent = 3},
                                       poly_power{.variable = 2, .exponent = 1}}};
    poly_degree_splitter splitter{};
};

}

TEST_F(PolyDegreeSplitterTest, EachPowerOfTheVariableGetsItsCoefficientInTheOthers) {
    // x^3 * y + 2 * x^3 - x + y + 5, in x: (y + 5) + (-1) x + 0 x^2 + (y + 2) x^3
    const poly_polynomial polynomial{.terms = {{one, integer(5)}, {x, integer(-1)}, {y, integer(1)},
                                               {x_cubed, integer(2)}, {x_cubed_y, integer(1)}}};
    const std::vector<poly_polynomial> expected{
        poly_polynomial{.terms = {{one, integer(5)}, {y, integer(1)}}},
        poly_polynomial{.terms = {{one, integer(-1)}}},
        poly_polynomial{},
        poly_polynomial{.terms = {{one, integer(2)}, {y, integer(1)}}}};
    EXPECT_EQ(splitter.split_by_degree(polynomial, 1), expected);
}

TEST_F(PolyDegreeSplitterTest, APolynomialFreeOfTheVariableIsItsOwnConstantCoefficient) {
    const poly_polynomial polynomial{.terms = {{one, integer(5)}, {y, integer(1)}}};
    EXPECT_EQ(splitter.split_by_degree(polynomial, 1), std::vector<poly_polynomial>{polynomial});
}

TEST_F(PolyDegreeSplitterTest, ZeroSplitsIntoOneZeroCoefficient) {
    EXPECT_EQ(splitter.split_by_degree(poly_polynomial{}, 1), std::vector<poly_polynomial>{poly_polynomial{}});
}
