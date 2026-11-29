#include <gtest/gtest.h>
#include "infrastructure/poly_render_cost_measurer.hpp"

namespace {

struct PolyRenderCostMeasurerTest : ::testing::Test {
    poly_monomial one{};
    poly_monomial x{.powers = {poly_power{.variable = 1, .exponent = 1}}};
    poly_monomial x_squared_y{.powers = {poly_power{.variable = 1, .exponent = 2},
                                         poly_power{.variable = 2, .exponent = 1}}};
    poly_render_cost_measurer measurer{};
};

}

TEST_F(PolyRenderCostMeasurerTest, ZeroIsOneLiteral) {
    EXPECT_EQ(measurer.measure_cost(poly_polynomial{}), 1u);
}

TEST_F(PolyRenderCostMeasurerTest, AUnitLeadingCoefficientIsLeftOut) {
    // x
    EXPECT_EQ(measurer.measure_cost(poly_polynomial{.terms = {{x, integer(1)}}}), 1u);
    // mul(-1, x)
    EXPECT_EQ(measurer.measure_cost(poly_polynomial{.terms = {{x, integer(-1)}}}), 3u);
}

TEST_F(PolyRenderCostMeasurerTest, ATermCountsItsCoefficientItsFactorsAndTheirProducts) {
    // mul(mul(3, pow(x, 2)), y)
    EXPECT_EQ(measurer.measure_cost(poly_polynomial{.terms = {{x_squared_y, integer(3)}}}), 7u);
}

TEST_F(PolyRenderCostMeasurerTest, ANegativeUnitTermAfterTheFirstIsSubtractedBare) {
    // sub(pow(x, 2) * y, x): 5 + 1 + 1
    EXPECT_EQ(measurer.measure_cost(poly_polynomial{.terms = {{x_squared_y, integer(1)}, {x, integer(-1)}}}), 7u);
    // add(x, 5)
    EXPECT_EQ(measurer.measure_cost(poly_polynomial{.terms = {{x, integer(1)}, {one, integer(5)}}}), 3u);
}
