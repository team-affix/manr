#include <any>
#include <gtest/gtest.h>
#include "infrastructure/boolean_comparer.hpp"

namespace {

struct BooleanComparerTest : public ::testing::Test {
    boolean_comparer sut;
};

}

TEST_F(BooleanComparerTest, EqualTruthValuesCompareEqual) {
    EXPECT_TRUE(sut(std::any(true), std::any(true)));
    EXPECT_TRUE(sut(std::any(false), std::any(false)));
}

TEST_F(BooleanComparerTest, DifferentTruthValuesCompareUnequal) {
    EXPECT_FALSE(sut(std::any(true), std::any(false)));
    EXPECT_FALSE(sut(std::any(false), std::any(true)));
}
