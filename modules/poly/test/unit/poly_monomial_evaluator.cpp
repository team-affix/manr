#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/poly_monomial_evaluator.hpp"

namespace {

struct PolyMonomialEvaluatorTest : ::testing::Test {
    // x is 4 and y is 9; inputs are given y first
    poly_monomial_evaluator evaluator{{9, 4}};
};

}

TEST_F(PolyMonomialEvaluatorTest, EvaluationBindsEachInputToItsVariable) {
    const poly_monomial x_squared_y{.powers = {poly_power{.variable = 4, .exponent = 2},
                                               poly_power{.variable = 9, .exponent = 1}}};
    EXPECT_EQ(evaluator.evaluate_monomial(x_squared_y, {integer(2), integer(3)}), integer(18));
}

TEST_F(PolyMonomialEvaluatorTest, TheConstantMonomialIsOne) {
    EXPECT_EQ(evaluator.evaluate_monomial(poly_monomial{}, {integer(2), integer(3)}), integer(1));
}
