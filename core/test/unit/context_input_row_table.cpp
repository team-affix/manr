#include <any>
#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/context_input_row_table.hpp"

namespace {

struct ContextInputRowTableTest : public ::testing::Test {
    context_input_row_table sut;
};

}

TEST_F(ContextInputRowTableTest, RowsAppendInOrder) {
    sut.append_context_input_row(0, {std::any(1), std::any(2)});
    sut.append_context_input_row(0, {std::any(3), std::any(4)});
    const std::vector<std::vector<std::any>>& rows = sut.get_context_input_rows(0);
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(std::any_cast<int>(rows[1][0]), 3);
    EXPECT_EQ(std::any_cast<int>(rows[1][1]), 4);
}

TEST_F(ContextInputRowTableTest, ANullaryContextStillGetsAnEmptyRow) {
    sut.append_context_input_row(2, {});
    ASSERT_EQ(sut.get_context_input_rows(2).size(), 1u);
    EXPECT_TRUE(sut.get_context_input_rows(2)[0].empty());
}

TEST_F(ContextInputRowTableTest, RowsAreKeptPerContext) {
    sut.append_context_input_row(0, {std::any(1)});
    sut.append_context_input_row(1, {std::any(2)});
    EXPECT_EQ(std::any_cast<int>(sut.get_context_input_rows(1)[0][0]), 2);
    EXPECT_EQ(sut.get_context_input_rows(0).size(), 1u);
}

TEST_F(ContextInputRowTableTest, ReadingAContextNeverAppendedToThrows) {
    EXPECT_THROW(sut.get_context_input_rows(0), std::out_of_range);
}
