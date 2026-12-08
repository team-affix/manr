#include <any>
#include <gtest/gtest.h>
#include "infrastructure/integer_comparer.hpp"
#include "value_objects/integer.hpp"

namespace {

struct IntegerComparerTest : public ::testing::Test {
    integer_comparer sut;
};

}

TEST_F(IntegerComparerTest, EqualIntegersCompareEqual) {
    EXPECT_TRUE(sut(std::any(integer(-3)), std::any(integer(-3))));
}

TEST_F(IntegerComparerTest, DifferentIntegersCompareUnequal) {
    EXPECT_FALSE(sut(std::any(integer(3)), std::any(integer(-3))));
}

TEST_F(IntegerComparerTest, IntegersPastAnyMachineWordCompareByValue) {
    const integer big = integer(1) << 100;
    EXPECT_TRUE(sut(std::any(big), std::any(integer(1) << 100)));
    EXPECT_FALSE(sut(std::any(big), std::any(integer(big + 1))));
}
