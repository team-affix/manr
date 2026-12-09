#include <any>
#include <optional>
#include <gtest/gtest.h>
#include "infrastructure/list_splitter.hpp"
#include "value_objects/integer_list.hpp"

namespace {

struct ListSplitterTest : public ::testing::Test {
    list_splitter sut;
};

}

TEST_F(ListSplitterTest, TheEmptyListDoesNotSplit) {
    EXPECT_FALSE(sut.split_value(std::any(integer_list{})).has_value());
}

TEST_F(ListSplitterTest, AListSplitsIntoItsHeadAndItsTail) {
    const std::optional<recursion_value_split> split = sut.split_value(std::any(integer_list{integer(3), integer(4),
                                                                                             integer(5)}));
    ASSERT_TRUE(split.has_value());
    ASSERT_EQ(split.value().fields.size(), 1u);
    EXPECT_EQ(std::any_cast<integer>(split.value().fields[0]), integer(3));
    ASSERT_EQ(split.value().children.size(), 1u);
    EXPECT_EQ(std::any_cast<integer_list>(split.value().children[0]), (integer_list{integer(4), integer(5)}));
}
