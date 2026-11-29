#include <optional>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/poly_quotient_finder.hpp"

using ::testing::_;
using ::testing::InSequence;
using ::testing::Return;

namespace {

struct MockMultiplyPolynomials {
    MOCK_METHOD(std::optional<poly_polynomial>, multiply, (const poly_polynomial&, const poly_polynomial&), (const));
};

struct MockSubtractPolynomials {
    MOCK_METHOD(std::optional<poly_polynomial>, subtract, (const poly_polynomial&, const poly_polynomial&), (const));
};

using test_quotient_finder_t = poly_quotient_finder<MockMultiplyPolynomials, MockSubtractPolynomials>;

struct PolyQuotientFinderTest : ::testing::Test {
    poly_monomial one{};
    poly_monomial x{.powers = {poly_power{.variable = 1, .exponent = 1}}};
    poly_monomial y{.powers = {poly_power{.variable = 2, .exponent = 1}}};
    poly_monomial x_squared{.powers = {poly_power{.variable = 1, .exponent = 2}}};
    ::testing::NiceMock<MockMultiplyPolynomials> multiply_polynomials;
    ::testing::NiceMock<MockSubtractPolynomials> subtract_polynomials;
    test_quotient_finder_t finder{multiply_polynomials, subtract_polynomials};
};

}

TEST_F(PolyQuotientFinderTest, EachStepRemovesTheLeadingTermUntilNothingRemains) {
    // (2x^2 + 2x) / (x + 1) = 2x
    const poly_polynomial dividend{.terms = {{x, integer(2)}, {x_squared, integer(2)}}};
    const poly_polynomial divisor{.terms = {{one, integer(1)}, {x, integer(1)}}};
    const poly_polynomial step{.terms = {{x, integer(2)}}};
    InSequence order;
    EXPECT_CALL(multiply_polynomials, multiply(step, divisor)).WillOnce(Return(dividend));
    EXPECT_CALL(subtract_polynomials, subtract(dividend, dividend)).WillOnce(Return(poly_polynomial{}));
    EXPECT_EQ(finder.find_quotient(dividend, divisor), std::optional<poly_polynomial>(step));
}

TEST_F(PolyQuotientFinderTest, ALeadingCoefficientNotDivisibleByTheDivisorsGivesNothing) {
    const poly_polynomial dividend{.terms = {{x, integer(3)}}};
    const poly_polynomial divisor{.terms = {{x, integer(2)}}};
    EXPECT_CALL(multiply_polynomials, multiply(_, _)).Times(0);
    EXPECT_FALSE(finder.find_quotient(dividend, divisor).has_value());
}

TEST_F(PolyQuotientFinderTest, ALeadingMonomialNotDivisibleByTheDivisorsGivesNothing) {
    const poly_polynomial dividend{.terms = {{x_squared, integer(1)}}};
    const poly_polynomial divisor{.terms = {{y, integer(1)}}};
    EXPECT_CALL(multiply_polynomials, multiply(_, _)).Times(0);
    EXPECT_FALSE(finder.find_quotient(dividend, divisor).has_value());
}

TEST_F(PolyQuotientFinderTest, AZeroDivisorGivesNothing) {
    EXPECT_FALSE(finder.find_quotient(poly_polynomial{.terms = {{x, integer(1)}}}, poly_polynomial{}).has_value());
}

TEST_F(PolyQuotientFinderTest, ZeroDividedByAnythingIsZero) {
    EXPECT_EQ(finder.find_quotient(poly_polynomial{}, poly_polynomial{.terms = {{x, integer(1)}}}),
              std::optional<poly_polynomial>(poly_polynomial{}));
}

TEST_F(PolyQuotientFinderTest, AMultiplicationWithoutAResultGivesNothing) {
    const poly_polynomial dividend{.terms = {{x_squared, integer(1)}}};
    const poly_polynomial divisor{.terms = {{x, integer(1)}}};
    EXPECT_CALL(multiply_polynomials, multiply(_, _)).WillOnce(Return(std::nullopt));
    EXPECT_FALSE(finder.find_quotient(dividend, divisor).has_value());
}

TEST_F(PolyQuotientFinderTest, MoreStepsThanTheTermLimitGiveNothing) {
    const test_quotient_finder_t capped{multiply_polynomials, subtract_polynomials, 0};
    // x^2 / x: the subtraction leaves x^2 again, so a step past the limit is needed
    const poly_polynomial dividend{.terms = {{x_squared, integer(1)}}};
    const poly_polynomial divisor{.terms = {{x, integer(1)}}};
    ON_CALL(multiply_polynomials, multiply(_, _)).WillByDefault(Return(poly_polynomial{}));
    ON_CALL(subtract_polynomials, subtract(_, _)).WillByDefault(Return(dividend));
    EXPECT_FALSE(capped.find_quotient(dividend, divisor).has_value());
}
