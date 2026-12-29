#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/evaluation_picker.hpp"

namespace {

struct EvaluationPickerTest : public ::testing::Test {
    evaluation_picker sut;
    evaluation first{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    evaluation second{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    record root{.outputs = {}, .steps = 0, .evaluations = {}};
    record other{.outputs = {}, .steps = 0, .evaluations = {}};
};

}

TEST_F(EvaluationPickerTest, NothingListedGivesNoEvaluations) {
    EXPECT_TRUE(sut.pick_evaluations({}).empty());
}

TEST_F(EvaluationPickerTest, TheEvaluationsAreGivenInTheOrderListed) {
    EXPECT_EQ(sut.pick_evaluations({{&second, &root}, {&first, &other}}), (std::vector<evaluation*>{&second, &first}));
}

TEST_F(EvaluationPickerTest, EvaluationsUnderTheSameRecordAreAllGiven) {
    EXPECT_EQ(sut.pick_evaluations({{&first, &root}, {&second, &root}}), (std::vector<evaluation*>{&first, &second}));
}
