#include <stdexcept>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/slack_finder.hpp"

namespace {

using ::testing::Ref;
using ::testing::Return;

struct MockGetBudget {
    MOCK_METHOD(size_t, get_budget, (), (const));
};
struct MockCountSteps {
    MOCK_METHOD(size_t, count_steps, (const record&), (const));
};

struct SlackFinderTest : public ::testing::Test {
    MockGetBudget get_budget;
    MockCountSteps count_steps;
    slack_finder<MockGetBudget, MockCountSteps> sut{get_budget, count_steps};
    record root{.output = {}, .steps = 0, .evaluations = {}};
};

}

TEST_F(SlackFinderTest, TheSlackIsTheBudgetLessTheStepsTheRecordTakes) {
    EXPECT_CALL(get_budget, get_budget()).WillOnce(Return(60));
    EXPECT_CALL(count_steps, count_steps(Ref(root))).WillOnce(Return(45));
    EXPECT_EQ(sut.find_slack(root), 15u);
}

TEST_F(SlackFinderTest, ARecordThatTakesItsWholeBudgetHasNone) {
    EXPECT_CALL(get_budget, get_budget()).WillOnce(Return(60));
    EXPECT_CALL(count_steps, count_steps(Ref(root))).WillOnce(Return(60));
    EXPECT_EQ(sut.find_slack(root), 0u);
}

TEST_F(SlackFinderTest, ARecordThatTakesNoStepsHasTheWholeBudget) {
    EXPECT_CALL(get_budget, get_budget()).WillOnce(Return(60));
    EXPECT_CALL(count_steps, count_steps(Ref(root))).WillOnce(Return(0));
    EXPECT_EQ(sut.find_slack(root), 60u);
}

TEST_F(SlackFinderTest, ARecordOverItsBudgetThrowsInDebug) {
    EXPECT_CALL(get_budget, get_budget()).WillOnce(Return(60));
    EXPECT_CALL(count_steps, count_steps(Ref(root))).WillOnce(Return(61));
    EXPECT_THROW(sut.find_slack(root), std::logic_error);
}
