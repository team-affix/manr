#include <stdexcept>
#include <gtest/gtest.h>
#include "infrastructure/function_pool.hpp"

namespace {

struct FunctionPoolTest : public ::testing::Test {
    function_pool pool;
    node x{.content = node::param{.index = 0}};
    node y{.content = node::param{.index = 1}};
};

}

TEST_F(FunctionPoolTest, GetReturnsTheRootInsertedUnderTheId) {
    const context_id body = pool.insert(&x);
    EXPECT_EQ(pool.get(body), &x);
}

TEST_F(FunctionPoolTest, EachInsertGetsANewId) {
    const context_id first = pool.insert(&x);
    const context_id second = pool.insert(&x);
    EXPECT_NE(first, second);
    EXPECT_EQ(pool.get(first), &x);
    EXPECT_EQ(pool.get(second), &x);
}

TEST_F(FunctionPoolTest, SetReplacesOnlyThatBodysRoot) {
    const context_id first = pool.insert(&x);
    const context_id second = pool.insert(&x);
    pool.set(first, &y);
    EXPECT_EQ(pool.get(first), &y);
    EXPECT_EQ(pool.get(second), &x);
}

TEST_F(FunctionPoolTest, ACopyIsRewrittenIndependently) {
    const context_id body = pool.insert(&x);
    function_pool copy = pool;
    copy.set(body, &y);
    EXPECT_EQ(pool.get(body), &x);
    EXPECT_EQ(copy.get(body), &y);
}

TEST_F(FunctionPoolTest, GetThrowsInDebugForAnIdNeverHandedOut) {
    pool.insert(&x);
    EXPECT_THROW(pool.get(1), std::logic_error);
}

TEST_F(FunctionPoolTest, SetThrowsInDebugForAnIdNeverHandedOut) {
    EXPECT_THROW(pool.set(0, &x), std::logic_error);
}
