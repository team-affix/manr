#include <gtest/gtest.h>
#include "infrastructure/poly_monomial_multiplier.hpp"

namespace {

struct PolyMonomialMultiplierTest : ::testing::Test {
    poly_monomial_multiplier multiplier{};
};

}

TEST_F(PolyMonomialMultiplierTest, PowersOfDistinctVariablesMergeInVariableOrder) {
    const poly_monomial lhs{.powers = {poly_power{.variable = 1, .exponent = 2},
                                       poly_power{.variable = 5, .exponent = 1}}};
    const poly_monomial rhs{.powers = {poly_power{.variable = 3, .exponent = 4}}};
    const poly_monomial expected{.powers = {poly_power{.variable = 1, .exponent = 2},
                                            poly_power{.variable = 3, .exponent = 4},
                                            poly_power{.variable = 5, .exponent = 1}}};
    EXPECT_EQ(multiplier.multiply_monomials(lhs, rhs), expected);
}

TEST_F(PolyMonomialMultiplierTest, ExponentsOfASharedVariableAdd) {
    const poly_monomial lhs{.powers = {poly_power{.variable = 1, .exponent = 2},
                                       poly_power{.variable = 2, .exponent = 1}}};
    const poly_monomial rhs{.powers = {poly_power{.variable = 2, .exponent = 3}}};
    const poly_monomial expected{.powers = {poly_power{.variable = 1, .exponent = 2},
                                            poly_power{.variable = 2, .exponent = 4}}};
    EXPECT_EQ(multiplier.multiply_monomials(lhs, rhs), expected);
}

TEST_F(PolyMonomialMultiplierTest, TheConstantMonomialIsTheIdentity) {
    const poly_monomial monomial{.powers = {poly_power{.variable = 7, .exponent = 3}}};
    EXPECT_EQ(multiplier.multiply_monomials(poly_monomial{}, monomial), monomial);
    EXPECT_EQ(multiplier.multiply_monomials(monomial, poly_monomial{}), monomial);
}
