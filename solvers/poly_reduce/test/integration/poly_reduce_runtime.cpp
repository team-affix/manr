#include <string>
#include <vector>
#include <gtest/gtest.h>
#include "runtime/poly_reduce_runtime.hpp"
#include "value_objects/poly_default_limits.hpp"

namespace {

struct PolyReduceRuntimeIntegrationTest : ::testing::Test {
    void drain(poly_reduce_runtime& runtime) {
        while (runtime.rewrites() < 3000 && runtime.next()) {}
    }
};

}

TEST_F(PolyReduceRuntimeIntegrationTest, TheProblemStartsAsItsParsedText) {
    poly_reduce_runtime runtime{"x * x + 2 * x", k_poly_default_limits, 1000};
    EXPECT_EQ(runtime.initial(), "x * x + 2 * x");
}

TEST_F(PolyReduceRuntimeIntegrationTest, LikeTermsCollectIntoOne) {
    poly_reduce_runtime runtime{"x + x + x", k_poly_default_limits, 1000};
    drain(runtime);
    EXPECT_EQ(runtime.best(), "3 * x");
    EXPECT_EQ(runtime.best_cost(), 3u);
}

TEST_F(PolyReduceRuntimeIntegrationTest, AnExpandedSquareFoldsBackIntoItsSquare) {
    poly_reduce_runtime runtime{"x^2 + 2 * x + 1", k_poly_default_limits, 1000};
    drain(runtime);
    EXPECT_EQ(runtime.best(), "(x + 1)^2");
}

TEST_F(PolyReduceRuntimeIntegrationTest, AHoleIsBoundToWhatMakesTheWholeSmallest) {
    poly_reduce_runtime runtime{"(?0 + 1)^2 - ?0^2", k_poly_default_limits, 1000};
    drain(runtime);
    EXPECT_EQ(runtime.best(), "1");
}

TEST_F(PolyReduceRuntimeIntegrationTest, TheDerivationStartsAtTheProblemAndEndsAtTheBest) {
    poly_reduce_runtime runtime{"x - x", k_poly_default_limits, 1000};
    drain(runtime);
    const std::vector<std::string> derivation = runtime.derivation();
    EXPECT_EQ(derivation.front(), "x - x");
    EXPECT_EQ(derivation.back(), "0");
}
