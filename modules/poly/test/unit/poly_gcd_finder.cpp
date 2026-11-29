#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/poly_gcd_finder.hpp"

namespace {

struct MockFindQuotient {
    MOCK_METHOD(std::optional<poly_polynomial>, find_quotient, (const poly_polynomial&, const poly_polynomial&),
                (const));
};

struct MockMultiplyPolynomials {
    MOCK_METHOD(std::optional<poly_polynomial>, multiply, (const poly_polynomial&, const poly_polynomial&), (const));
};

struct MockSubtractPolynomials {
    MOCK_METHOD(std::optional<poly_polynomial>, subtract, (const poly_polynomial&, const poly_polynomial&), (const));
};

struct MockMultiplyMonomials {
    MOCK_METHOD(poly_monomial, multiply_monomials, (const poly_monomial&, const poly_monomial&), (const));
};

struct MockSplitByDegree {
    MOCK_METHOD(std::vector<poly_polynomial>, split_by_degree, (const poly_polynomial&, uint32_t), (const));
};

using test_gcd_finder_t = poly_gcd_finder<MockFindQuotient, MockMultiplyPolynomials, MockSubtractPolynomials,
                                          MockMultiplyMonomials, MockSplitByDegree>;

// In one variable the gcd is found by Euclid over the rationals, with no collaborator.
struct PolyGcdFinderTest : ::testing::Test {
    // a polynomial in the variable 1, coefficients lowest degree first
    poly_polynomial dense(const std::vector<int>& coefficients) {
        poly_polynomial polynomial;
        for (size_t degree = 0; degree < coefficients.size(); ++degree) {
            if (coefficients[degree] == 0)
                continue;
            poly_monomial monomial;
            if (degree > 0)
                monomial.powers.push_back(poly_power{.variable = 1, .exponent = static_cast<uint32_t>(degree)});
            polynomial.terms.emplace(monomial, integer(coefficients[degree]));
        }
        return polynomial;
    }

    ::testing::StrictMock<MockFindQuotient> find_quotient;
    ::testing::StrictMock<MockMultiplyPolynomials> multiply_polynomials;
    ::testing::StrictMock<MockSubtractPolynomials> subtract_polynomials;
    ::testing::StrictMock<MockMultiplyMonomials> multiply_monomials;
    ::testing::StrictMock<MockSplitByDegree> split_by_degree;
    test_gcd_finder_t finder{find_quotient, multiply_polynomials, subtract_polynomials, multiply_monomials,
                             split_by_degree};
};

}

TEST_F(PolyGcdFinderTest, TheGcdOfTwoPolynomialsIsTheirPrimitiveCommonFactor) {
    // x^2 - 1 and 2x^2 + 4x + 2 share x + 1
    EXPECT_EQ(finder.find_gcd(dense({-1, 0, 1}), dense({2, 4, 2})), std::optional<poly_polynomial>{dense({1, 1})});
}

TEST_F(PolyGcdFinderTest, PolynomialsWithNoCommonFactorHaveGcdOne) {
    EXPECT_EQ(finder.find_gcd(dense({1, 0, 1}), dense({1, 1})), std::optional<poly_polynomial>{dense({1})});
}

TEST_F(PolyGcdFinderTest, TheGcdHasAPositiveLeadingCoefficient) {
    EXPECT_EQ(finder.find_gcd(dense({1, -1}), dense({-1, 1})), std::optional<poly_polynomial>{dense({-1, 1})});
}

TEST_F(PolyGcdFinderTest, ZeroHasNoGcd) {
    EXPECT_FALSE(finder.find_gcd(poly_polynomial{}, dense({1, 1})).has_value());
    EXPECT_FALSE(finder.find_gcd(dense({1, 1}), poly_polynomial{}).has_value());
}
