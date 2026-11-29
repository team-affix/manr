#include <optional>
#include <variant>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/list_condition_evaluator.hpp"
#include "value_objects/integer.hpp"

using ::testing::_;
using ::testing::Return;

namespace {

struct MockEvaluateAt {
    MOCK_METHOD(std::optional<const expr*>, evaluate_at, (const expr*, const expr*));
};
struct MockFindLiteralValue {
    MOCK_METHOD(std::optional<integer>, find_value, (const expr*));
};

constexpr uint32_t k_less = 40;

// literals are nullary functors whose id is their value plus 100
struct ListConditionEvaluatorTest : ::testing::Test {
    ListConditionEvaluatorTest() {
        ON_CALL(find_literal_value, find_value(_)).WillByDefault([](const expr* e) -> std::optional<integer> {
            const expr::functor* functor = std::get_if<expr::functor>(&e->content);
            if (functor == nullptr || !functor->args.empty() || functor->id < 100)
                return std::nullopt;
            return integer(static_cast<int>(functor->id) - 100);
        });
        ON_CALL(evaluate_at, evaluate_at(left, input)).WillByDefault(Return(literal(2)));
        ON_CALL(evaluate_at, evaluate_at(right, input)).WillByDefault(Return(literal(3)));
    }
    const expr* literal(int value) { return pool.make_functor(static_cast<uint32_t>(value + 100), {}); }

    expr_pool pool{};
    ::testing::NiceMock<MockEvaluateAt> evaluate_at;
    ::testing::NiceMock<MockFindLiteralValue> find_literal_value;
    list_condition_evaluator<MockEvaluateAt, MockFindLiteralValue> evaluator{evaluate_at, find_literal_value, k_less};
    const expr* left = pool.make_functor(1, {});
    const expr* right = pool.make_functor(2, {});
    const expr* input = pool.make_functor(3, {});
};

}

TEST_F(ListConditionEvaluatorTest, ALessThanHoldsWhereTheLeftValueIsSmaller) {
    EXPECT_EQ(evaluator.evaluate_condition_at(pool.make_functor(k_less, {left, right}), input),
              std::optional<bool>(true));
}

TEST_F(ListConditionEvaluatorTest, ALessThanFailsWhereTheLeftValueIsNotSmaller) {
    EXPECT_EQ(evaluator.evaluate_condition_at(pool.make_functor(k_less, {right, left}), input),
              std::optional<bool>(false));
    EXPECT_EQ(evaluator.evaluate_condition_at(pool.make_functor(k_less, {left, left}), input),
              std::optional<bool>(false));
}

TEST_F(ListConditionEvaluatorTest, AValueThatIsNotALiteralGivesNoAnswer) {
    ON_CALL(evaluate_at, evaluate_at(right, input)).WillByDefault(Return(pool.make_functor(5, {})));
    EXPECT_EQ(evaluator.evaluate_condition_at(pool.make_functor(k_less, {left, right}), input), std::nullopt);
}

TEST_F(ListConditionEvaluatorTest, ASideWithoutAValueGivesNoAnswer) {
    ON_CALL(evaluate_at, evaluate_at(left, input)).WillByDefault(Return(std::nullopt));
    EXPECT_EQ(evaluator.evaluate_condition_at(pool.make_functor(k_less, {left, right}), input), std::nullopt);
}

TEST_F(ListConditionEvaluatorTest, AnyOtherConditionGivesNoAnswer) {
    EXPECT_EQ(evaluator.evaluate_condition_at(pool.make_functor(41, {left, right}), input), std::nullopt);
    EXPECT_EQ(evaluator.evaluate_condition_at(pool.make_functor(k_less, {left}), input), std::nullopt);
    EXPECT_EQ(evaluator.evaluate_condition_at(pool.make_var(0), input), std::nullopt);
}
