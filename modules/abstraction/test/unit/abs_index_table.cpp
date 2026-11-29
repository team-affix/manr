#include <cstddef>
#include <optional>
#include <gtest/gtest.h>
#include "infrastructure/abs_index_table.hpp"
#include "infrastructure/expr_pool.hpp"

namespace {

struct AbsIndexTableTest : ::testing::Test {
    expr_pool pool{};
    abs_index_table table{};
};

}

TEST_F(AbsIndexTableTest, AnEmptyTableHoldsNoIndex) {
    EXPECT_EQ(table.size(), 0u);
    EXPECT_EQ(table.find_index(pool.make_functor(7, {})), std::nullopt);
}

TEST_F(AbsIndexTableTest, EachInsertedSymbolIsTheNextIndex) {
    table.insert(7);
    table.insert(9);
    EXPECT_EQ(table.size(), 2u);
    EXPECT_EQ(table.get_symbol(0), 7u);
    EXPECT_EQ(table.get_symbol(1), 9u);
    EXPECT_EQ(table.find_index(pool.make_functor(7, {})), std::optional<size_t>(0));
    EXPECT_EQ(table.find_index(pool.make_functor(9, {})), std::optional<size_t>(1));
}

TEST_F(AbsIndexTableTest, OnlyANullaryIndexSymbolIsAnIndex) {
    table.insert(7);
    EXPECT_EQ(table.find_index(pool.make_functor(7, {pool.make_functor(8, {})})), std::nullopt);
    EXPECT_EQ(table.find_index(pool.make_functor(8, {})), std::nullopt);
    EXPECT_EQ(table.find_index(pool.make_var(7)), std::nullopt);
}
