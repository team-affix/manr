#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/poly_degree_splitter.hpp"
#include "infrastructure/poly_gcd_finder.hpp"
#include "infrastructure/poly_monomial_multiplier.hpp"
#include "infrastructure/poly_multiplier.hpp"
#include "infrastructure/poly_quotient_finder.hpp"
#include "infrastructure/poly_subtractor.hpp"

namespace {

using multiplier_t = poly_multiplier<poly_monomial_multiplier>;
using quotient_finder_t = poly_quotient_finder<multiplier_t, poly_subtractor>;
using gcd_finder_t =
    poly_gcd_finder<quotient_finder_t, multiplier_t, poly_subtractor, poly_monomial_multiplier, poly_degree_splitter>;

// In several variables the gcd goes through contents and pseudo-remainders, so it needs real exact arithmetic.
struct PolyGcdFinderIntegrationTest : ::testing::Test {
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
    // a polynomial in the variables 1 and 2: {coefficient, exponent of 1, exponent of 2} per term
    poly_polynomial sparse(const std::vector<std::vector<int>>& terms) {
        poly_polynomial polynomial;
        for (const std::vector<int>& term : terms) {
            poly_monomial monomial;
            if (term[1] > 0)
                monomial.powers.push_back(poly_power{.variable = 1, .exponent = static_cast<uint32_t>(term[1])});
            if (term[2] > 0)
                monomial.powers.push_back(poly_power{.variable = 2, .exponent = static_cast<uint32_t>(term[2])});
            polynomial.terms.emplace(monomial, integer(term[0]));
        }
        return polynomial;
    }

    poly_monomial_multiplier monomial_multiplier{};
    poly_degree_splitter degree_splitter{};
    poly_subtractor subtractor{};
    multiplier_t multiplier{monomial_multiplier};
    quotient_finder_t quotient_finder{multiplier, subtractor};
    gcd_finder_t finder{quotient_finder, multiplier, subtractor, monomial_multiplier, degree_splitter};
};

}

TEST_F(PolyGcdFinderIntegrationTest, TheGcdInTwoVariablesIsTheirCommonFactor) {
    // x^2 - y^2 and x^2 - 2xy + y^2 share x - y
    const poly_polynomial gcd = finder.find_gcd(sparse({{1, 2, 0}, {-1, 0, 2}}),
                                                sparse({{1, 2, 0}, {-2, 1, 1}, {1, 0, 2}})).value();
    EXPECT_TRUE(gcd == sparse({{1, 1, 0}, {-1, 0, 1}}) || gcd == sparse({{-1, 1, 0}, {1, 0, 1}}));
}

TEST_F(PolyGcdFinderIntegrationTest, TheGcdInTwoVariablesKeepsACommonContent) {
    // y * (x + 1) and y * (x - 1) share y
    EXPECT_EQ(finder.find_gcd(sparse({{1, 1, 1}, {1, 0, 1}}), sparse({{1, 1, 1}, {-1, 0, 1}})),
              std::optional<poly_polynomial>{sparse({{1, 0, 1}})});
}

TEST_F(PolyGcdFinderIntegrationTest, PolynomialsInTwoVariablesWithNoCommonFactorHaveGcdOne) {
    // x + y and x - y
    EXPECT_EQ(finder.find_gcd(sparse({{1, 1, 0}, {1, 0, 1}}), sparse({{1, 1, 0}, {-1, 0, 1}})),
              std::optional<poly_polynomial>{dense({1})});
}

TEST_F(PolyGcdFinderIntegrationTest, APolynomialFreeOfOneVariableSharesOnlyItsFactorsInTheOther) {
    // x + 1 and (x + 1) * y
    EXPECT_EQ(finder.find_gcd(dense({1, 1}), sparse({{1, 1, 1}, {1, 0, 1}})),
              std::optional<poly_polynomial>{dense({1, 1})});
}
