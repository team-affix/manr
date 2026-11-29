#include <cstdint>
#include <optional>
#include <variant>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/logic_leaf_condition_evaluator.hpp"
#include "value_objects/integer.hpp"

using ::testing::_;
using ::testing::Invoke;

namespace {

struct MockFindLiteralValue {
    MOCK_METHOD(std::optional<integer>, find_value, (const expr*));
};

constexpr uint32_t k_first = 1;
constexpr uint32_t k_second = 2;
constexpr uint32_t k_point = 20;

// literals are nullary functors whose id is their value plus 100
struct LogicLeafConditionEvaluatorTest : ::testing::Test {
    LogicLeafConditionEvaluatorTest() {
        ON_CALL(find_literal_value, find_value(_)).WillByDefault(Invoke([](const expr* e) -> std::optional<integer> {
            const expr::functor* functor = std::get_if<expr::functor>(&e->content);
            if (functor == nullptr || !functor->args.empty() || functor->id < 100)
                return std::nullopt;
            return integer(static_cast<int>(functor->id) - 100);
        }));
    }

    ::testing::NiceMock<MockFindLiteralValue> find_literal_value;
    logic_leaf_condition_evaluator<MockFindLiteralValue> evaluator{find_literal_value, {k_first, k_second}};
    const expr zero{expr::functor{.id = 100, .args = {}}};
    const expr one{expr::functor{.id = 101, .args = {}}};
    const expr two{expr::functor{.id = 102, .args = {}}};
    const expr first{expr::functor{.id = k_first, .args = {}}};
    const expr second{expr::functor{.id = k_second, .args = {}}};
    const expr unknown{expr::functor{.id = 9, .args = {}}};
    const expr hole{expr::var{.index = 0}};
    const expr input{expr::functor{.id = k_point, .args = {&one, &zero}}};
};

}

TEST_F(LogicLeafConditionEvaluatorTest, AVariableIsItsCoordinate) {
    EXPECT_EQ(evaluator.evaluate_condition_at(&first, &input), std::optional<bool>(true));
    EXPECT_EQ(evaluator.evaluate_condition_at(&second, &input), std::optional<bool>(false));
}

TEST_F(LogicLeafConditionEvaluatorTest, AConstantIsItself) {
    EXPECT_EQ(evaluator.evaluate_condition_at(&one, &input), std::optional<bool>(true));
    EXPECT_EQ(evaluator.evaluate_condition_at(&zero, &input), std::optional<bool>(false));
}

TEST_F(LogicLeafConditionEvaluatorTest, AValueOtherThanZeroOrOneHasNoAnswer) {
    EXPECT_FALSE(evaluator.evaluate_condition_at(&two, &input).has_value());
}

TEST_F(LogicLeafConditionEvaluatorTest, AnUnknownSymbolHasNoAnswer) {
    EXPECT_FALSE(evaluator.evaluate_condition_at(&unknown, &input).has_value());
}

TEST_F(LogicLeafConditionEvaluatorTest, AHoleHasNoAnswer) {
    EXPECT_FALSE(evaluator.evaluate_condition_at(&hole, &input).has_value());
}

TEST_F(LogicLeafConditionEvaluatorTest, AFunctorWithArgumentsHasNoAnswer) {
    const expr applied{expr::functor{.id = 9, .args = {&first}}};
    EXPECT_FALSE(evaluator.evaluate_condition_at(&applied, &input).has_value());
}

TEST_F(LogicLeafConditionEvaluatorTest, AnInputOfTheWrongWidthHasNoAnswer) {
    const expr narrow{expr::functor{.id = k_point, .args = {&one}}};
    EXPECT_FALSE(evaluator.evaluate_condition_at(&one, &narrow).has_value());
}

TEST_F(LogicLeafConditionEvaluatorTest, AnInputThatIsAHoleHasNoAnswer) {
    EXPECT_FALSE(evaluator.evaluate_condition_at(&one, &hole).has_value());
}
