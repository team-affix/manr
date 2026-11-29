#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/poly_polynomial_evaluator.hpp"

using ::testing::Return;

namespace {

struct MockEvaluateMonomial {
    MOCK_METHOD(integer, evaluate_monomial, (const poly_monomial&, const std::vector<integer>&), (const));
};

struct PolyPolynomialEvaluatorTest : ::testing::Test {
    std::vector<integer> inputs{integer(2), integer(3)};
    poly_monomial x{.powers = {poly_power{.variable = 4, .exponent = 1}}};
    poly_monomial y{.powers = {poly_power{.variable = 9, .exponent = 1}}};
    ::testing::NiceMock<MockEvaluateMonomial> evaluate_monomial;
    poly_polynomial_evaluator<MockEvaluateMonomial> evaluator{evaluate_monomial};
};

}

TEST_F(PolyPolynomialEvaluatorTest, TheValueIsTheSumOfEachCoefficientTimesItsMonomialsValue) {
    EXPECT_CALL(evaluate_monomial, evaluate_monomial(x, inputs)).WillOnce(Return(integer(3)));
    EXPECT_CALL(evaluate_monomial, evaluate_monomial(y, inputs)).WillOnce(Return(integer(2)));
    const poly_polynomial polynomial{.terms = {{x, integer(10)}, {y, integer(1)}}};
    EXPECT_EQ(evaluator.evaluate(polynomial, inputs), integer(32));
}

TEST_F(PolyPolynomialEvaluatorTest, ZeroIsZeroAnywhere) {
    EXPECT_EQ(evaluator.evaluate(poly_polynomial{}, inputs), integer(0));
}
