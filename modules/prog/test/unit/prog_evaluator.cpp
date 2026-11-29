#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/prog_evaluator.hpp"

using ::testing::_;
using ::testing::ElementsAre;
using ::testing::IsEmpty;
using ::testing::Return;

namespace {

struct MockInterpret {
    MOCK_METHOD(std::optional<const expr*>, interpret,
                (const expr*, (const std::vector<const expr*>&), (const std::vector<const expr*>&)));
};

constexpr uint32_t k_point = 40;

struct ProgEvaluatorTest : ::testing::Test {
    ::testing::NiceMock<MockInterpret> interpret;
    prog_evaluator<MockInterpret> evaluator{interpret, k_point};
    const expr model{expr::functor{.id = 1, .args = {}}};
    const expr first{expr::functor{.id = 101, .args = {}}};
    const expr second{expr::functor{.id = 102, .args = {}}};
    const expr value{expr::functor{.id = 107, .args = {}}};
    const expr pair{expr::functor{.id = k_point, .args = {&first, &second}}};
    const expr single{expr::functor{.id = k_point, .args = {&first}}};
};

}

TEST_F(ProgEvaluatorTest, AnInputThatIsNotATupleIsTheOneArgument) {
    EXPECT_CALL(interpret, interpret(&model, IsEmpty(), ElementsAre(&first))).WillOnce(Return(&value));
    EXPECT_EQ(evaluator.evaluate_at(&model, &first), std::optional<const expr*>(&value));
}

TEST_F(ProgEvaluatorTest, ATupleIsSpreadOverTheParameters) {
    EXPECT_CALL(interpret, interpret(&model, IsEmpty(), ElementsAre(&first, &second))).WillOnce(Return(&value));
    EXPECT_EQ(evaluator.evaluate_at(&model, &pair), std::optional<const expr*>(&value));
}

TEST_F(ProgEvaluatorTest, ATupleThatDoesNotSpreadIsTakenWhole) {
    EXPECT_CALL(interpret, interpret(&model, IsEmpty(), ElementsAre(&first, &second))).WillOnce(Return(std::nullopt));
    EXPECT_CALL(interpret, interpret(&model, IsEmpty(), ElementsAre(&pair))).WillOnce(Return(&value));
    EXPECT_EQ(evaluator.evaluate_at(&model, &pair), std::optional<const expr*>(&value));
}

TEST_F(ProgEvaluatorTest, AOneElementTupleIsOnlySpread) {
    EXPECT_CALL(interpret, interpret(&model, IsEmpty(), ElementsAre(&first))).WillOnce(Return(std::nullopt));
    EXPECT_CALL(interpret, interpret(&model, IsEmpty(), ElementsAre(&single))).Times(0);
    EXPECT_FALSE(evaluator.evaluate_at(&model, &single).has_value());
}

TEST_F(ProgEvaluatorTest, AModelWithoutAValueHasNone) {
    ON_CALL(interpret, interpret(_, _, _)).WillByDefault(Return(std::nullopt));
    EXPECT_FALSE(evaluator.evaluate_at(&model, &pair).has_value());
}
