#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/prog_condition_evaluator.hpp"
#include "value_objects/integer.hpp"

using ::testing::ElementsAre;
using ::testing::IsEmpty;
using ::testing::Return;

namespace {

struct MockInterpret {
    MOCK_METHOD(std::optional<const expr*>, interpret,
                (const expr*, (const std::vector<const expr*>&), (const std::vector<const expr*>&)));
};
struct MockFindLiteralValue {
    MOCK_METHOD(std::optional<integer>, find_value, (const expr*));
};

constexpr uint32_t k_point = 40;

struct ProgConditionEvaluatorTest : ::testing::Test {
    ProgConditionEvaluatorTest() {
        ON_CALL(find_literal_value, find_value(&zero)).WillByDefault(Return(integer(0)));
        ON_CALL(find_literal_value, find_value(&three)).WillByDefault(Return(integer(3)));
    }

    ::testing::NiceMock<MockInterpret> interpret;
    ::testing::NiceMock<MockFindLiteralValue> find_literal_value;
    prog_condition_evaluator<MockInterpret, MockFindLiteralValue> evaluator{interpret, find_literal_value, k_point};
    const expr condition{expr::functor{.id = 1, .args = {}}};
    const expr zero{expr::functor{.id = 100, .args = {}}};
    const expr three{expr::functor{.id = 103, .args = {}}};
    const expr first{expr::functor{.id = 50, .args = {}}};
    const expr second{expr::functor{.id = 51, .args = {}}};
    const expr pair{expr::functor{.id = k_point, .args = {&first, &second}}};
    const expr record{expr::functor{.id = 60, .args = {&first}}};
};

}

TEST_F(ProgConditionEvaluatorTest, AConditionHoldsWhereItsValueIsNonzero) {
    EXPECT_CALL(interpret, interpret(&condition, ElementsAre(&record), IsEmpty())).WillOnce(Return(&three));
    EXPECT_EQ(evaluator.evaluate_condition_at(&condition, &record), std::optional<bool>(true));
}

TEST_F(ProgConditionEvaluatorTest, AConditionFailsWhereItsValueIsZero) {
    EXPECT_CALL(interpret, interpret(&condition, ElementsAre(&record), IsEmpty())).WillOnce(Return(&zero));
    EXPECT_EQ(evaluator.evaluate_condition_at(&condition, &record), std::optional<bool>(false));
}

TEST_F(ProgConditionEvaluatorTest, ATupleBindsItsArgumentsInOrder) {
    EXPECT_CALL(interpret, interpret(&condition, ElementsAre(&first, &second), IsEmpty())).WillOnce(Return(&three));
    EXPECT_EQ(evaluator.evaluate_condition_at(&condition, &pair), std::optional<bool>(true));
}

TEST_F(ProgConditionEvaluatorTest, AValueThatIsNotALiteralHasNoAnswer) {
    EXPECT_CALL(interpret, interpret(&condition, ElementsAre(&record), IsEmpty())).WillOnce(Return(&first));
    EXPECT_FALSE(evaluator.evaluate_condition_at(&condition, &record).has_value());
}

TEST_F(ProgConditionEvaluatorTest, AConditionWithoutAValueHasNoAnswer) {
    EXPECT_CALL(interpret, interpret(&condition, ElementsAre(&record), IsEmpty())).WillOnce(Return(std::nullopt));
    EXPECT_FALSE(evaluator.evaluate_condition_at(&condition, &record).has_value());
}
