#include <optional>
#include <gtest/gtest.h>
#include "infrastructure/poly_subtractor.hpp"

namespace {

struct PolySubtractorTest : ::testing::Test {
    poly_monomial one{};
    poly_monomial x{.powers = {poly_power{.variable = 1, .exponent = 1}}};
    poly_monomial y{.powers = {poly_power{.variable = 2, .exponent = 1}}};
    poly_subtractor subtractor{};
};

}

TEST_F(PolySubtractorTest, TheDifferenceSubtractsTheCoefficientsOfEachMonomial) {
    const poly_polynomial lhs{.terms = {{one, integer(1)}, {x, integer(2)}}};
    const poly_polynomial rhs{.terms = {{x, integer(3)}, {y, integer(-1)}}};
    const poly_polynomial expected{.terms = {{one, integer(1)}, {x, integer(-1)}, {y, integer(1)}}};
    EXPECT_EQ(subtractor.subtract(lhs, rhs), std::optional<poly_polynomial>(expected));
}

TEST_F(PolySubtractorTest, APolynomialMinusItselfIsZero) {
    const poly_polynomial polynomial{.terms = {{one, integer(1)}, {x, integer(2)}}};
    EXPECT_EQ(subtractor.subtract(polynomial, polynomial), std::optional<poly_polynomial>(poly_polynomial{}));
}

TEST_F(PolySubtractorTest, ADifferencePastTheTermLimitGivesNothing) {
    const poly_subtractor capped{2};
    const poly_polynomial lhs{.terms = {{one, integer(1)}, {x, integer(1)}}};
    const poly_polynomial rhs{.terms = {{y, integer(1)}}};
    EXPECT_FALSE(capped.subtract(lhs, rhs).has_value());
}
