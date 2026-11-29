#include <optional>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/poly_multiplier.hpp"

using ::testing::_;
using ::testing::Return;
using ::testing::ReturnArg;

namespace {

struct MockMultiplyMonomials {
    MOCK_METHOD(poly_monomial, multiply_monomials, (const poly_monomial&, const poly_monomial&), (const));
};

struct PolyMultiplierTest : ::testing::Test {
    PolyMultiplierTest() {
        ON_CALL(multiply_monomials, multiply_monomials(one, _)).WillByDefault(ReturnArg<1>());
        ON_CALL(multiply_monomials, multiply_monomials(x, one)).WillByDefault(Return(x));
        ON_CALL(multiply_monomials, multiply_monomials(x, x)).WillByDefault(Return(x_squared));
        ON_CALL(multiply_monomials, multiply_monomials(x, y)).WillByDefault(Return(xy));
        ON_CALL(multiply_monomials, multiply_monomials(y, x)).WillByDefault(Return(xy));
        ON_CALL(multiply_monomials, multiply_monomials(y, y)).WillByDefault(Return(y_squared));
    }

    poly_monomial one{};
    poly_monomial x{.powers = {poly_power{.variable = 1, .exponent = 1}}};
    poly_monomial y{.powers = {poly_power{.variable = 2, .exponent = 1}}};
    poly_monomial x_squared{.powers = {poly_power{.variable = 1, .exponent = 2}}};
    poly_monomial y_squared{.powers = {poly_power{.variable = 2, .exponent = 2}}};
    poly_monomial xy{.powers = {poly_power{.variable = 1, .exponent = 1}, poly_power{.variable = 2, .exponent = 1}}};
    ::testing::NiceMock<MockMultiplyMonomials> multiply_monomials;
    poly_multiplier<MockMultiplyMonomials> multiplier{multiply_monomials};
};

}

TEST_F(PolyMultiplierTest, TheProductMultipliesEveryPairOfTerms) {
    // (2x + 3) * 5 = 10x + 15
    const poly_polynomial lhs{.terms = {{one, integer(3)}, {x, integer(2)}}};
    const poly_polynomial rhs{.terms = {{one, integer(5)}}};
    const poly_polynomial expected{.terms = {{one, integer(15)}, {x, integer(10)}}};
    EXPECT_EQ(multiplier.multiply(lhs, rhs), std::optional<poly_polynomial>(expected));
}

TEST_F(PolyMultiplierTest, TermsMeetingTheSameMonomialAddAndVanishWhenTheyCancel) {
    // (x + y) * (x - y) = x^2 - y^2: the two xy terms cancel
    const poly_polynomial lhs{.terms = {{x, integer(1)}, {y, integer(1)}}};
    const poly_polynomial rhs{.terms = {{x, integer(1)}, {y, integer(-1)}}};
    const poly_polynomial expected{.terms = {{x_squared, integer(1)}, {y_squared, integer(-1)}}};
    EXPECT_EQ(multiplier.multiply(lhs, rhs), std::optional<poly_polynomial>(expected));
}

TEST_F(PolyMultiplierTest, EachPairOfMonomialsIsMultipliedByTheMonomialMultiplier) {
    const poly_polynomial lhs{.terms = {{x, integer(1)}}};
    const poly_polynomial rhs{.terms = {{y, integer(1)}}};
    EXPECT_CALL(multiply_monomials, multiply_monomials(x, y)).WillOnce(Return(xy));
    const poly_polynomial expected{.terms = {{xy, integer(1)}}};
    EXPECT_EQ(multiplier.multiply(lhs, rhs), std::optional<poly_polynomial>(expected));
}

TEST_F(PolyMultiplierTest, AProductPastTheTermLimitGivesNothing) {
    const poly_multiplier<MockMultiplyMonomials> capped{multiply_monomials, 2};
    // (x + y) * (x + y) = x^2 + 2xy + y^2
    const poly_polynomial sum{.terms = {{x, integer(1)}, {y, integer(1)}}};
    EXPECT_FALSE(capped.multiply(sum, sum).has_value());
}
