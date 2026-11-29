#include <optional>
#include <gtest/gtest.h>
#include "infrastructure/poly_adder.hpp"

namespace {

struct PolyAdderTest : ::testing::Test {
    poly_monomial one{};
    poly_monomial x{.powers = {poly_power{.variable = 1, .exponent = 1}}};
    poly_monomial y{.powers = {poly_power{.variable = 2, .exponent = 1}}};
    poly_adder adder{};
};

}

TEST_F(PolyAdderTest, TheSumAddsTheCoefficientsOfEachMonomial) {
    const poly_polynomial lhs{.terms = {{one, integer(1)}, {x, integer(2)}}};
    const poly_polynomial rhs{.terms = {{x, integer(3)}, {y, integer(-1)}}};
    const poly_polynomial expected{.terms = {{one, integer(1)}, {x, integer(5)}, {y, integer(-1)}}};
    EXPECT_EQ(adder.add(lhs, rhs), std::optional<poly_polynomial>(expected));
}

TEST_F(PolyAdderTest, TermsThatCancelAreDropped) {
    const poly_polynomial lhs{.terms = {{one, integer(1)}, {x, integer(2)}}};
    const poly_polynomial rhs{.terms = {{x, integer(-2)}}};
    const poly_polynomial expected{.terms = {{one, integer(1)}}};
    EXPECT_EQ(adder.add(lhs, rhs), std::optional<poly_polynomial>(expected));
}

TEST_F(PolyAdderTest, ASumPastTheTermLimitGivesNothing) {
    const poly_adder capped{2};
    const poly_polynomial lhs{.terms = {{one, integer(1)}, {x, integer(1)}}};
    const poly_polynomial rhs{.terms = {{y, integer(1)}}};
    EXPECT_FALSE(capped.add(lhs, rhs).has_value());
}
