#include <cstdint>
#include <optional>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/abs_binder_counter.hpp"
#include "infrastructure/expr_pool.hpp"
#include "value_objects/integer.hpp"

using ::testing::_;
using ::testing::Invoke;

namespace {

struct MockFindLiteralValue {
    MOCK_METHOD(std::optional<integer>, find_value, (const expr*), (const));
};

// literals are nullary functors whose id is their value plus 100
struct AbsBinderCounterTest : ::testing::Test {
    AbsBinderCounterTest() {
        ON_CALL(find_literal_value, find_value(_)).WillByDefault(Invoke([](const expr* e) -> std::optional<integer> {
            const expr::functor* functor = std::get_if<expr::functor>(&e->content);
            if (functor == nullptr || !functor->args.empty() || functor->id < 100)
                return std::nullopt;
            return integer(static_cast<int>(functor->id) - 100);
        }));
    }
    const expr* literal(int value) { return pool.make_functor(static_cast<uint32_t>(value + 100), {}); }

    expr_pool pool{};
    ::testing::NiceMock<MockFindLiteralValue> find_literal_value;
    abs_symbols symbols{.lambda = 1, .lambdas = 2, .application = 3, .binding = 4};
    abs_binder_counter<MockFindLiteralValue> counter{find_literal_value, symbols};
    const expr* body = pool.make_functor(20, {});
};

}

TEST_F(AbsBinderCounterTest, ALambdaIntroducesOneBinder) {
    EXPECT_EQ(counter.count_binders(pool.make_functor(1, {body})), 1u);
}

TEST_F(AbsBinderCounterTest, ALamsIntroducesAsManyBindersAsItsCount) {
    EXPECT_EQ(counter.count_binders(pool.make_functor(2, {literal(3), body})), 3u);
}

TEST_F(AbsBinderCounterTest, ALamsWhoseCountIsNotALiteralIntroducesNone) {
    EXPECT_EQ(counter.count_binders(pool.make_functor(2, {body, body})), 0u);
}

TEST_F(AbsBinderCounterTest, ALamsWhoseCountIsOutOfRangeIntroducesNone) {
    EXPECT_EQ(counter.count_binders(pool.make_functor(2, {literal(0), body})), 0u);
    EXPECT_EQ(counter.count_binders(pool.make_functor(2, {literal(2000), body})), 0u);
}

TEST_F(AbsBinderCounterTest, ABinderSymbolOfTheWrongArityIntroducesNone) {
    EXPECT_EQ(counter.count_binders(pool.make_functor(1, {body, body})), 0u);
    EXPECT_EQ(counter.count_binders(pool.make_functor(2, {literal(2)})), 0u);
}

TEST_F(AbsBinderCounterTest, AnythingElseIntroducesNone) {
    EXPECT_EQ(counter.count_binders(pool.make_functor(3, {body, body})), 0u);
    EXPECT_EQ(counter.count_binders(pool.make_var(0)), 0u);
}
