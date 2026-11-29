#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/abs_reducer.hpp"
#include "infrastructure/expr_pool.hpp"
#include "value_objects/integer.hpp"

using ::testing::_;
using ::testing::Invoke;
using ::testing::Return;

namespace {

struct MockSubstituteIndex {
    MOCK_METHOD(const expr*, substitute, (const expr*, size_t, const expr*));
};

struct MockShiftIndices {
    MOCK_METHOD(const expr*, shift, (const expr*, int, size_t));
};

struct MockCountBinders {
    MOCK_METHOD(size_t, count_binders, (const expr*), (const));
};

struct MockMakeLiteral {
    MOCK_METHOD(const expr*, make_literal, (const integer&));
};

struct MockMakeFunctor {
    MOCK_METHOD(const expr*, make_functor, (uint32_t, const std::vector<const expr*>&));
};

constexpr uint32_t k_lambda = 1;
constexpr uint32_t k_lambdas = 2;
constexpr uint32_t k_application = 3;
constexpr uint32_t k_binding = 4;

using test_reducer_t =
    abs_reducer<MockSubstituteIndex, MockShiftIndices, MockCountBinders, MockMakeLiteral, MockMakeFunctor>;

struct AbsReducerTest : ::testing::Test {
    AbsReducerTest() {
        ON_CALL(count_binders, count_binders(_)).WillByDefault(Return(0u));
        ON_CALL(count_binders, count_binders(lam)).WillByDefault(Return(1u));
        ON_CALL(count_binders, count_binders(lams)).WillByDefault(Return(3u));
        ON_CALL(make_literal, make_literal(_)).WillByDefault(Invoke([this](const integer& value) {
            return pool.make_functor(static_cast<uint32_t>(100 + value.convert_to<int>()), {});
        }));
        ON_CALL(make_functor, make_functor(_, _))
            .WillByDefault(Invoke([this](uint32_t id, const std::vector<const expr*>& args) {
                return pool.make_functor(id, args);
            }));
    }
    test_reducer_t make_reducer(size_t max_reductions) {
        return test_reducer_t{substitute_index, shift_indices, count_binders, make_literal, make_functor, symbols,
                              max_reductions};
    }
    // the beta step: `shift(substitute(body, 0, shift(argument, 1, 0)), -1, 0)`, each result a fresh leaf
    void expect_beta_step(const expr* of_body, const expr* to_result) {
        EXPECT_CALL(shift_indices, shift(argument, 1, 0)).WillOnce(Return(lifted));
        EXPECT_CALL(substitute_index, substitute(of_body, 0, lifted)).WillOnce(Return(substituted));
        EXPECT_CALL(shift_indices, shift(substituted, -1, 0)).WillOnce(Return(to_result));
    }

    expr_pool pool{};
    ::testing::NiceMock<MockSubstituteIndex> substitute_index;
    ::testing::NiceMock<MockShiftIndices> shift_indices;
    ::testing::NiceMock<MockCountBinders> count_binders;
    ::testing::NiceMock<MockMakeLiteral> make_literal;
    ::testing::NiceMock<MockMakeFunctor> make_functor;
    abs_symbols symbols{.lambda = k_lambda, .lambdas = k_lambdas, .application = k_application,
                        .binding = k_binding};
    const expr* body = pool.make_functor(20, {});
    const expr* argument = pool.make_functor(21, {});
    const expr* lifted = pool.make_functor(22, {});
    const expr* substituted = pool.make_functor(23, {});
    const expr* result = pool.make_functor(24, {});
    const expr* lam = pool.make_functor(k_lambda, {body});
    const expr* lams = pool.make_functor(k_lambdas, {pool.make_functor(103, {}), body});
};

}

TEST_F(AbsReducerTest, AnApplicationOfALambdaIsBetaReduced) {
    test_reducer_t reducer = make_reducer(10);
    expect_beta_step(body, result);
    EXPECT_EQ(reducer.reduce(pool.make_functor(k_application, {lam, argument})), std::optional<const expr*>(result));
}

TEST_F(AbsReducerTest, ALetIsBetaReducedWithItsValueAsTheArgument) {
    test_reducer_t reducer = make_reducer(10);
    expect_beta_step(body, result);
    EXPECT_EQ(reducer.reduce(pool.make_functor(k_binding, {argument, body})), std::optional<const expr*>(result));
}

TEST_F(AbsReducerTest, ALamsTakesItsOutermostBinderAndKeepsTheRest) {
    test_reducer_t reducer = make_reducer(10);
    const expr* rest = pool.make_functor(k_lambdas, {pool.make_functor(102, {}), body});
    expect_beta_step(rest, result);
    EXPECT_EQ(reducer.reduce(pool.make_functor(k_application, {lams, argument})), std::optional<const expr*>(result));
}

TEST_F(AbsReducerTest, AnApplicationOfANonLambdaStays) {
    test_reducer_t reducer = make_reducer(10);
    const expr* application = pool.make_functor(k_application, {body, argument});
    EXPECT_CALL(substitute_index, substitute(_, _, _)).Times(0);
    EXPECT_EQ(reducer.reduce(application), std::optional<const expr*>(application));
}

TEST_F(AbsReducerTest, NothingWhenTheBudgetRunsOut) {
    test_reducer_t reducer = make_reducer(0);
    EXPECT_EQ(reducer.reduce(pool.make_functor(k_application, {lam, argument})), std::nullopt);
}

TEST_F(AbsReducerTest, AReducedExpressionIsRememberedAndNotReducedAgain) {
    test_reducer_t reducer = make_reducer(10);
    expect_beta_step(body, result);
    const expr* application = pool.make_functor(k_application, {lam, argument});
    reducer.reduce(application);
    EXPECT_EQ(reducer.reduce(application), std::optional<const expr*>(result));
}
