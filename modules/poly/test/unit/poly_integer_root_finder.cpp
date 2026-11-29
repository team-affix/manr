#include <optional>
#include <gtest/gtest.h>
#include "infrastructure/poly_integer_root_finder.hpp"

namespace {

struct PolyIntegerRootFinderTest : ::testing::Test {
    poly_integer_root_finder finder{};
};

}

TEST_F(PolyIntegerRootFinderTest, APerfectPowerHasItsRoot) {
    EXPECT_EQ(finder.find_integer_root(integer(81), 4), std::optional<integer>(integer(3)));
    EXPECT_EQ(finder.find_integer_root(integer(1), 7), std::optional<integer>(integer(1)));
}

TEST_F(PolyIntegerRootFinderTest, ANegativeValueHasANegativeOddRoot) {
    EXPECT_EQ(finder.find_integer_root(integer(-27), 3), std::optional<integer>(integer(-3)));
}

TEST_F(PolyIntegerRootFinderTest, ANegativeValueHasNoEvenRoot) {
    EXPECT_FALSE(finder.find_integer_root(integer(-16), 2).has_value());
}

TEST_F(PolyIntegerRootFinderTest, ZeroHasNoRoot) {
    EXPECT_FALSE(finder.find_integer_root(integer(0), 3).has_value());
}

TEST_F(PolyIntegerRootFinderTest, AValueThatIsNoPerfectPowerHasNoRoot) {
    EXPECT_FALSE(finder.find_integer_root(integer(80), 4).has_value());
}

TEST_F(PolyIntegerRootFinderTest, RootsPast64BitsAreExact) {
    const integer root("12345678901234567890123");
    EXPECT_EQ(finder.find_integer_root(integer(boost::multiprecision::pow(root, 5)), 5), std::optional<integer>(root));
}
