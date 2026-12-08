#include <any>
#include <gtest/gtest.h>
#include "infrastructure/list_comparer.hpp"
#include "value_objects/integer_list.hpp"

namespace {

struct ListComparerTest : public ::testing::Test {
    list_comparer sut;
};

}

TEST_F(ListComparerTest, ListsWithTheSameIntegersInTheSameOrderCompareEqual) {
    EXPECT_TRUE(sut(std::any(integer_list{integer(1), integer(2)}), std::any(integer_list{integer(1), integer(2)})));
}

TEST_F(ListComparerTest, EmptyListsCompareEqual) {
    EXPECT_TRUE(sut(std::any(integer_list{}), std::any(integer_list{})));
}

TEST_F(ListComparerTest, ListsOfDifferentLengthsCompareUnequal) {
    EXPECT_FALSE(sut(std::any(integer_list{integer(1)}), std::any(integer_list{integer(1), integer(1)})));
}

TEST_F(ListComparerTest, ListsDifferingInOneIntegerCompareUnequal) {
    EXPECT_FALSE(sut(std::any(integer_list{integer(1), integer(2)}), std::any(integer_list{integer(1), integer(3)})));
}

TEST_F(ListComparerTest, TheSameIntegersInAnotherOrderCompareUnequal) {
    EXPECT_FALSE(sut(std::any(integer_list{integer(1), integer(2)}), std::any(integer_list{integer(2), integer(1)})));
}
