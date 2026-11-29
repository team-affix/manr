#include <optional>
#include <gtest/gtest.h>
#include "infrastructure/arith_literal_table.hpp"
#include "infrastructure/expr_pool.hpp"
#include "value_objects/integer.hpp"

namespace {

struct ArithLiteralTableTest : ::testing::Test {
    expr_pool pool{};
    arith_literal_table table{};
};

}

TEST_F(ArithLiteralTableTest, AnEmptyTableHoldsNoLiteral) {
    EXPECT_EQ(table.find_value(pool.make_functor(7, {})), std::nullopt);
}

TEST_F(ArithLiteralTableTest, AnInsertedSymbolReadsBackItsValue) {
    table.insert(7, integer(-3));
    table.insert(9, integer("18446744073709551614"));
    EXPECT_EQ(table.find_value(pool.make_functor(7, {})), std::optional<integer>(-3));
    EXPECT_EQ(table.find_value(pool.make_functor(9, {})), std::optional<integer>(integer("18446744073709551614")));
}

TEST_F(ArithLiteralTableTest, ASymbolKeepsItsFirstValue) {
    table.insert(7, integer(-3));
    table.insert(7, integer(4));
    EXPECT_EQ(table.find_value(pool.make_functor(7, {})), std::optional<integer>(-3));
}

TEST_F(ArithLiteralTableTest, OnlyANullaryLiteralSymbolIsALiteral) {
    table.insert(7, integer(-3));
    EXPECT_EQ(table.find_value(pool.make_functor(7, {pool.make_functor(8, {})})), std::nullopt);
    EXPECT_EQ(table.find_value(pool.make_functor(8, {})), std::nullopt);
    EXPECT_EQ(table.find_value(pool.make_var(7)), std::nullopt);
}
