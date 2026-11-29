#include <optional>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/poly_exponentiator.hpp"

using ::testing::_;
using ::testing::InSequence;
using ::testing::Return;

namespace {

struct MockMultiplyPolynomials {
    MOCK_METHOD(std::optional<poly_polynomial>, multiply, (const poly_polynomial&, const poly_polynomial&), (const));
};

struct PolyExponentiatorTest : ::testing::Test {
    poly_monomial one{};
    poly_monomial x{.powers = {poly_power{.variable = 1, .exponent = 1}}};
    poly_monomial x_squared{.powers = {poly_power{.variable = 1, .exponent = 2}}};
    poly_polynomial unit{.terms = {{one, integer(1)}}};
    poly_polynomial base{.terms = {{x, integer(1)}}};
    poly_polynomial squared{.terms = {{x_squared, integer(1)}}};
    ::testing::NiceMock<MockMultiplyPolynomials> multiply_polynomials;
    poly_exponentiator<MockMultiplyPolynomials> exponentiator{multiply_polynomials};
};

}

TEST_F(PolyExponentiatorTest, TheZerothPowerIsOneWithoutMultiplying) {
    EXPECT_CALL(multiply_polynomials, multiply(_, _)).Times(0);
    EXPECT_EQ(exponentiator.power(base, 0), std::optional<poly_polynomial>(unit));
}

TEST_F(PolyExponentiatorTest, EachStepMultipliesTheResultSoFarByTheBase) {
    InSequence order;
    EXPECT_CALL(multiply_polynomials, multiply(unit, base)).WillOnce(Return(base));
    EXPECT_CALL(multiply_polynomials, multiply(base, base)).WillOnce(Return(squared));
    EXPECT_EQ(exponentiator.power(base, 2), std::optional<poly_polynomial>(squared));
}

TEST_F(PolyExponentiatorTest, AMultiplicationWithoutAResultGivesNothing) {
    EXPECT_CALL(multiply_polynomials, multiply(unit, base)).WillOnce(Return(base));
    EXPECT_CALL(multiply_polynomials, multiply(base, base)).WillOnce(Return(std::nullopt));
    EXPECT_FALSE(exponentiator.power(base, 3).has_value());
}
