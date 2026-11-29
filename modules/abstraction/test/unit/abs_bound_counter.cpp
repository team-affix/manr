#include <cstddef>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/abs_bound_counter.hpp"
#include "infrastructure/expr_pool.hpp"

using ::testing::_;
using ::testing::Return;

namespace {

struct MockCountBinders {
    MOCK_METHOD(size_t, count_binders, (const expr*), (const));
};

struct AbsBoundCounterTest : ::testing::Test {
    AbsBoundCounterTest() {
        ON_CALL(count_binders, count_binders(_)).WillByDefault(Return(0u));
        ON_CALL(count_binders, count_binders(lams)).WillByDefault(Return(3u));
    }

    expr_pool pool{};
    ::testing::NiceMock<MockCountBinders> count_binders;
    abs_symbols symbols{.lambda = 1, .lambdas = 2, .application = 3, .binding = 4};
    abs_bound_counter<MockCountBinders> counter{count_binders, symbols};
    const expr* left = pool.make_functor(20, {});
    const expr* right = pool.make_functor(21, {});
    const expr* lams = pool.make_functor(2, {pool.make_functor(103, {}), right});
};

}

TEST_F(AbsBoundCounterTest, ABinderBodySitsUnderTheBindersItIntroduces) {
    EXPECT_EQ(counter.count_bound(lams, 1), 3u);
}

TEST_F(AbsBoundCounterTest, AnArgumentBeforeTheBodySitsUnderNone) {
    EXPECT_EQ(counter.count_bound(lams, 0), 0u);
}

TEST_F(AbsBoundCounterTest, ALetBindsOneInItsSecondArgumentOnly) {
    const expr* let = pool.make_functor(4, {left, right});
    EXPECT_EQ(counter.count_bound(let, 0), 0u);
    EXPECT_EQ(counter.count_bound(let, 1), 1u);
}

TEST_F(AbsBoundCounterTest, AnyOtherFunctorBindsNothing) {
    EXPECT_EQ(counter.count_bound(pool.make_functor(3, {left, right}), 1), 0u);
}
