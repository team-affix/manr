#include <cstddef>
#include <optional>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/abs_body_finder.hpp"
#include "infrastructure/expr_pool.hpp"

using ::testing::_;
using ::testing::Return;

namespace {

struct MockCountBinders {
    MOCK_METHOD(size_t, count_binders, (const expr*), (const));
};

struct AbsBodyFinderTest : ::testing::Test {
    AbsBodyFinderTest() {
        ON_CALL(count_binders, count_binders(_)).WillByDefault(Return(0u));
        ON_CALL(count_binders, count_binders(inner)).WillByDefault(Return(1u));
        ON_CALL(count_binders, count_binders(outer)).WillByDefault(Return(1u));
        ON_CALL(count_binders, count_binders(pair)).WillByDefault(Return(2u));
    }

    expr_pool pool{};
    ::testing::NiceMock<MockCountBinders> count_binders;
    abs_body_finder<MockCountBinders> finder{count_binders};
    const expr* body = pool.make_functor(20, {});
    const expr* inner = pool.make_functor(1, {body});
    const expr* outer = pool.make_functor(1, {inner});
    const expr* pair = pool.make_functor(2, {pool.make_functor(102, {}), body});
};

}

TEST_F(AbsBodyFinderTest, NoBindersIsTheFunctionItself) {
    EXPECT_EQ(finder.find_body(body, 0), std::optional<const expr*>(body));
}

TEST_F(AbsBodyFinderTest, NestedLambdasAreUnwrappedOneAtATime) {
    EXPECT_EQ(finder.find_body(outer, 2), std::optional<const expr*>(body));
    EXPECT_EQ(finder.find_body(outer, 1), std::optional<const expr*>(inner));
}

TEST_F(AbsBodyFinderTest, ALamsIsUnwrappedAllAtOnce) {
    EXPECT_EQ(finder.find_body(pair, 2), std::optional<const expr*>(body));
}

TEST_F(AbsBodyFinderTest, AFunctionWithTooFewBindersHasNoBody) {
    EXPECT_EQ(finder.find_body(outer, 3), std::nullopt);
}

TEST_F(AbsBodyFinderTest, ALamsThatBindsPastTheCountHasNoBody) {
    EXPECT_EQ(finder.find_body(pair, 1), std::nullopt);
}
