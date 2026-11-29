#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/poly_interpolator.hpp"

using ::testing::_;
using ::testing::Return;

namespace {

struct MockEvaluateMonomial {
    MOCK_METHOD(integer, evaluate_monomial, (const poly_monomial&, const std::vector<integer>&), (const));
};

using test_interpolator_t = poly_interpolator<MockEvaluateMonomial>;

struct PolyInterpolatorTest : ::testing::Test {
    std::vector<poly_sample> line{{.inputs = {0}, .output = 1}, {.inputs = {1}, .output = 3},
                                  {.inputs = {2}, .output = 5}};
    ::testing::NiceMock<MockEvaluateMonomial> evaluate_monomial;
};

}

TEST_F(PolyInterpolatorTest, TooFewSamplesToCheckBeyondTheUnknownsGiveNothingWithoutEvaluating) {
    const test_interpolator_t interpolator{evaluate_monomial, {4}, 84};
    EXPECT_CALL(evaluate_monomial, evaluate_monomial(_, _)).Times(0);
    EXPECT_FALSE(interpolator.interpolate({line[0], line[1]}, 1, 0).has_value());
}

TEST_F(PolyInterpolatorTest, MoreUnknownsThanTheLimitGiveNothingWithoutEvaluating) {
    const test_interpolator_t interpolator{evaluate_monomial, {9, 4}, 5};
    EXPECT_CALL(evaluate_monomial, evaluate_monomial(_, _)).Times(0);
    EXPECT_FALSE(interpolator.interpolate(line, 2, 0).has_value());
}

TEST_F(PolyInterpolatorTest, EachRowHoldsTheValueOfEveryMonomialAtItsSample) {
    // degree 1 in one variable: monomials 1 and x, each evaluated at the first two samples that pin them
    const test_interpolator_t interpolator{evaluate_monomial, {4}, 84};
    const poly_monomial one{};
    const poly_monomial x{.powers = {poly_power{.variable = 4, .exponent = 1}}};
    EXPECT_CALL(evaluate_monomial, evaluate_monomial(one, line[0].inputs)).WillOnce(Return(integer(1)));
    EXPECT_CALL(evaluate_monomial, evaluate_monomial(x, line[0].inputs)).WillOnce(Return(integer(0)));
    EXPECT_CALL(evaluate_monomial, evaluate_monomial(one, line[1].inputs)).WillOnce(Return(integer(1)));
    EXPECT_CALL(evaluate_monomial, evaluate_monomial(x, line[1].inputs)).WillOnce(Return(integer(1)));
    const std::optional<poly_interpolant> interpolant = interpolator.interpolate(line, 1, 0);
    ASSERT_TRUE(interpolant.has_value());
    const poly_polynomial expected{.terms = {{one, integer(1)}, {x, integer(2)}}};
    EXPECT_EQ(interpolant.value().polynomial, expected);
    EXPECT_EQ(interpolant.value().unknowns, 2u);
}
