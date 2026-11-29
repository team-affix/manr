#include <optional>
#include <variant>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/num_condition_evaluator.hpp"
#include "value_objects/integer.hpp"

using ::testing::_;
using ::testing::Invoke;
using ::testing::Return;

namespace {

struct MockEvaluateInnerConditionAt {
    MOCK_METHOD(std::optional<bool>, evaluate_condition_at, (const expr*, const expr*));
};
struct MockEvaluateAt {
    MOCK_METHOD(std::optional<const expr*>, evaluate_at, (const expr*, const expr*));
};
struct MockFindLiteralValue {
    MOCK_METHOD(std::optional<integer>, find_value, (const expr*));
};
struct MockFindPrimality {
    MOCK_METHOD(std::optional<bool>, find_primality, (const integer&));
};

constexpr uint32_t k_prime = 30;
constexpr uint32_t k_is_prime = 31;

// literals are nullary functors whose id is their value plus 100
struct NumConditionEvaluatorTest : ::testing::Test {
    NumConditionEvaluatorTest() {
        ON_CALL(find_literal_value, find_value(_)).WillByDefault(Invoke([](const expr* e) -> std::optional<integer> {
            const expr::functor* functor = std::get_if<expr::functor>(&e->content);
            if (functor == nullptr || !functor->args.empty() || functor->id < 100)
                return std::nullopt;
            return integer(static_cast<int>(functor->id) - 100);
        }));
        ON_CALL(evaluate_at, evaluate_at(variable, input)).WillByDefault(Return(literal(4)));
    }
    const expr* literal(int value) { return pool.make_functor(static_cast<uint32_t>(value + 100), {}); }

    expr_pool pool{};
    ::testing::NiceMock<MockEvaluateInnerConditionAt> evaluate_inner_condition_at;
    ::testing::NiceMock<MockEvaluateAt> evaluate_at;
    ::testing::NiceMock<MockFindLiteralValue> find_literal_value;
    ::testing::NiceMock<MockFindPrimality> find_primality;
    num_condition_evaluator<MockEvaluateInnerConditionAt, MockEvaluateAt, MockFindLiteralValue, MockFindPrimality>
        evaluator{evaluate_inner_condition_at, evaluate_at, find_literal_value, find_primality,
                  num_symbols{.prime = k_prime, .is_prime = k_is_prime}};
    const expr* variable = pool.make_functor(1, {});
    const expr* input = pool.make_functor(2, {});
};

}

TEST_F(NumConditionEvaluatorTest, PrimalityHoldsAsACondition) {
    EXPECT_CALL(find_primality, find_primality(integer(4))).WillOnce(Return(false));
    EXPECT_EQ(evaluator.evaluate_condition_at(pool.make_functor(k_is_prime, {variable}), input),
              std::optional<bool>(false));
}

TEST_F(NumConditionEvaluatorTest, TheArgumentIsValuedByTheNumberEvaluator) {
    const expr* nested = pool.make_functor(k_prime, {variable});
    EXPECT_CALL(evaluate_at, evaluate_at(nested, input)).WillOnce(Return(literal(11)));
    EXPECT_CALL(find_primality, find_primality(integer(11))).WillOnce(Return(true));
    EXPECT_EQ(evaluator.evaluate_condition_at(pool.make_functor(k_is_prime, {nested}), input),
              std::optional<bool>(true));
}

TEST_F(NumConditionEvaluatorTest, EveryOtherConditionGoesToTheInnerDomain) {
    const expr* other = pool.make_functor(9, {variable});
    EXPECT_CALL(evaluate_inner_condition_at, evaluate_condition_at(other, input)).WillOnce(Return(true));
    EXPECT_EQ(evaluator.evaluate_condition_at(other, input), std::optional<bool>(true));
}

TEST_F(NumConditionEvaluatorTest, AnArgumentWithoutAValueHasNoAnswer) {
    EXPECT_CALL(evaluate_at, evaluate_at(variable, input)).WillOnce(Return(std::nullopt));
    EXPECT_FALSE(evaluator.evaluate_condition_at(pool.make_functor(k_is_prime, {variable}), input).has_value());
}

TEST_F(NumConditionEvaluatorTest, NoPrimalityPastTheSieveHasNoAnswer) {
    EXPECT_CALL(find_primality, find_primality(integer(4))).WillOnce(Return(std::nullopt));
    EXPECT_FALSE(evaluator.evaluate_condition_at(pool.make_functor(k_is_prime, {variable}), input).has_value());
}
