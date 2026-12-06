#include <stdexcept>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/slack_finder.hpp"

namespace {

using ::testing::Return;

struct MockGetStepBudget {
    MOCK_METHOD(size_t, get_step_budget, (), (const));
};
struct MockGetSteps {
    MOCK_METHOD(size_t, get_steps, (const invocation*), (const));
};

struct SlackFinderTest : public ::testing::Test {
    MockGetStepBudget get_step_budget;
    MockGetSteps get_steps;
    slack_finder<MockGetStepBudget, MockGetSteps> sut{get_step_budget, get_steps};
    invocation root{nullptr, {}};
};

}

TEST_F(SlackFinderTest, TheSlackIsTheBudgetLessTheStepsTheRowTakes) {
    EXPECT_CALL(get_step_budget, get_step_budget()).WillOnce(Return(60));
    EXPECT_CALL(get_steps, get_steps(&root)).WillOnce(Return(45));
    EXPECT_EQ(sut.find_slack(&root), 15u);
}

TEST_F(SlackFinderTest, ARowThatTakesItsWholeBudgetHasNone) {
    EXPECT_CALL(get_step_budget, get_step_budget()).WillOnce(Return(60));
    EXPECT_CALL(get_steps, get_steps(&root)).WillOnce(Return(60));
    EXPECT_EQ(sut.find_slack(&root), 0u);
}

TEST_F(SlackFinderTest, ARowOverItsBudgetThrowsInDebug) {
    EXPECT_CALL(get_step_budget, get_step_budget()).WillOnce(Return(60));
    EXPECT_CALL(get_steps, get_steps(&root)).WillOnce(Return(61));
    EXPECT_THROW(sut.find_slack(&root), std::logic_error);
}
