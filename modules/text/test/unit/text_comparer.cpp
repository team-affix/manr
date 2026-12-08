#include <any>
#include <string>
#include <gtest/gtest.h>
#include "infrastructure/text_comparer.hpp"

namespace {

struct TextComparerTest : public ::testing::Test {
    text_comparer sut;
};

}

TEST_F(TextComparerTest, EqualTextsAreEqual) {
    EXPECT_TRUE(sut(std::any(std::string("ab")), std::any(std::string("ab"))));
}

TEST_F(TextComparerTest, DifferentTextsAreNotEqual) {
    EXPECT_FALSE(sut(std::any(std::string("ab")), std::any(std::string("ba"))));
    EXPECT_FALSE(sut(std::any(std::string("ab")), std::any(std::string("a"))));
}
