#include <any>
#include <optional>
#include <gtest/gtest.h>
#include "infrastructure/integer_digit_splitter.hpp"
#include "value_objects/integer.hpp"

namespace {

struct IntegerDigitSplitterTest : public ::testing::Test {
    integer_digit_splitter sut{integer(10)};
};

}

TEST_F(IntegerDigitSplitterTest, ZeroDoesNotSplit) {
    EXPECT_FALSE(sut.split_value(std::any(integer(0))).has_value());
}

TEST_F(IntegerDigitSplitterTest, ANegativeNumberDoesNotSplit) {
    EXPECT_FALSE(sut.split_value(std::any(integer(-31))).has_value());
}

TEST_F(IntegerDigitSplitterTest, APositiveNumberSplitsIntoItsLastDigitAndItsOtherDigits) {
    const std::optional<recursion_value_split> split = sut.split_value(std::any(integer(437)));
    ASSERT_TRUE(split.has_value());
    ASSERT_EQ(split.value().fields.size(), 1u);
    EXPECT_EQ(std::any_cast<integer>(split.value().fields[0]), integer(7));
    ASSERT_EQ(split.value().children.size(), 1u);
    EXPECT_EQ(std::any_cast<integer>(split.value().children[0]), integer(43));
}

TEST_F(IntegerDigitSplitterTest, TheBaseIsTheOneGiven) {
    const integer_digit_splitter binary{integer(2)};
    const std::optional<recursion_value_split> split = binary.split_value(std::any(integer(13)));
    ASSERT_TRUE(split.has_value());
    EXPECT_EQ(std::any_cast<integer>(split.value().fields[0]), integer(1));
    EXPECT_EQ(std::any_cast<integer>(split.value().children[0]), integer(6));
}
