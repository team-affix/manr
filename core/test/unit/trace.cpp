#include <any>
#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/trace.hpp"

namespace {

struct TraceTest : public ::testing::Test {
    trace sut;
    node x{.content = node::param{.index = 0}};
    node y{.content = node::param{.index = 1}};
};

}

TEST_F(TraceTest, OutputsAppendToTheNodesColumnInOrder) {
    sut.record_output(0, &x, std::any(1));
    sut.record_output(0, &x, std::any(2));
    const std::vector<std::any>& column = sut.get_column(0, &x);
    ASSERT_EQ(column.size(), 2u);
    EXPECT_EQ(std::any_cast<int>(column[0]), 1);
    EXPECT_EQ(std::any_cast<int>(column[1]), 2);
}

TEST_F(TraceTest, EachNodeHasItsOwnColumn) {
    sut.record_output(0, &x, std::any(1));
    sut.record_output(0, &y, std::any(2));
    EXPECT_EQ(sut.get_column(0, &x).size(), 1u);
    EXPECT_EQ(std::any_cast<int>(sut.get_column(0, &y)[0]), 2);
}

TEST_F(TraceTest, TheSameNodeInTwoBodiesHasTwoColumns) {
    sut.record_output(0, &x, std::any(1));
    sut.record_output(1, &x, std::any(2));
    sut.record_output(1, &x, std::any(3));
    EXPECT_EQ(sut.get_column(0, &x).size(), 1u);
    EXPECT_EQ(sut.get_column(1, &x).size(), 2u);
}

TEST_F(TraceTest, ArgumentsAppendOneRowPerActivation) {
    sut.record_arguments(0, {std::any(1), std::any(2)});
    sut.record_arguments(0, {std::any(3), std::any(4)});
    const std::vector<std::vector<std::any>>& rows = sut.get_arguments(0);
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(std::any_cast<int>(rows[1][0]), 3);
    EXPECT_EQ(std::any_cast<int>(rows[1][1]), 4);
}

TEST_F(TraceTest, ANullaryBodyStillGetsAnEmptyArgumentRow) {
    sut.record_arguments(2, {});
    ASSERT_EQ(sut.get_arguments(2).size(), 1u);
    EXPECT_TRUE(sut.get_arguments(2)[0].empty());
}

TEST_F(TraceTest, ArgumentsAreKeptPerBody) {
    sut.record_arguments(0, {std::any(1)});
    sut.record_arguments(1, {std::any(2)});
    EXPECT_EQ(std::any_cast<int>(sut.get_arguments(1)[0][0]), 2);
    EXPECT_EQ(sut.get_arguments(0).size(), 1u);
}

TEST_F(TraceTest, ReadingWhatWasNeverRecordedThrows) {
    EXPECT_THROW(sut.get_column(0, &x), std::out_of_range);
    EXPECT_THROW(sut.get_arguments(0), std::out_of_range);
}
