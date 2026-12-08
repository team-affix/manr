#include <any>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/record_inliner.hpp"

namespace {

// The caller's evaluation has records at the call 4, at its read argument 3 and at its unread arguments 2 and 1. The
// call's record owns the callee's evaluation, with records at the callee's nodes 50 (a param) and 52, which owns
// `deep`.
struct RecordInlinerTest : public ::testing::Test {
    record_inliner sut;

    std::shared_ptr<const expression> syntax =
        std::make_shared<const expression>(expression{.parameter_types = {}, .root = 4, .nodes = {}});
    std::shared_ptr<const expression> callee =
        std::make_shared<const expression>(expression{.parameter_types = {}, .root = 52, .nodes = {}});
    evaluation inlined_into{.expression = syntax, .arguments = {}, .records = {}};
    evaluation* callee_evaluation = nullptr;
    evaluation* deep = nullptr;
    inlined_call inlined{.copied = {{52, 100}}, .duplicated = {{3, 101}}, .erased = {2, 1}};

    void SetUp() override {
        std::unique_ptr<evaluation> made =
            std::make_unique<evaluation>(evaluation{.expression = callee, .arguments = {}, .records = {}});
        std::unique_ptr<evaluation> made_deep =
            std::make_unique<evaluation>(evaluation{.expression = callee, .arguments = {}, .records = {}});
        callee_evaluation = made.get();
        deep = made_deep.get();
        made->records.emplace(50, record{.output = 30, .steps = 0, .evaluations = {}});
        made->records.emplace(52, record{.output = 60, .steps = 5, .evaluations = {}});
        made->records.at(52).evaluations.push_back(std::move(made_deep));
        inlined_into.records.emplace(1, record{.output = 10, .steps = 0, .evaluations = {}});
        inlined_into.records.emplace(2, record{.output = 20, .steps = 4, .evaluations = {}});
        inlined_into.records.emplace(3, record{.output = 30, .steps = 0, .evaluations = {}});
        inlined_into.records.emplace(4, record{.output = 60, .steps = 1, .evaluations = {}});
        inlined_into.records.at(4).evaluations.push_back(std::move(made));
    }
};

}

TEST_F(RecordInlinerTest, TheCalleesRecordsMoveIntoTheEvaluationUnderTheirCopiesIdsWithWhatTheyOwn) {
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, inlined);
    const record& moved = inlined_into.records.at(100);
    EXPECT_EQ(std::any_cast<int>(moved.output), 60);
    EXPECT_EQ(moved.steps, 5u);
    ASSERT_EQ(moved.evaluations.size(), 1u);
    EXPECT_EQ(moved.evaluations.front().get(), deep);
}

TEST_F(RecordInlinerTest, ADuplicatedArgumentNodeGetsItsArgumentsValueAndNoSteps) {
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, inlined);
    const record& duplicate = inlined_into.records.at(101);
    EXPECT_EQ(std::any_cast<int>(duplicate.output), 30);
    EXPECT_EQ(duplicate.steps, 0u);
    EXPECT_TRUE(duplicate.evaluations.empty());
    EXPECT_EQ(std::any_cast<int>(inlined_into.records.at(3).output), 30);
}

TEST_F(RecordInlinerTest, TheCallsRecordThenTheUnreadArgumentsRecordsAreTakenOut) {
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, inlined);
    ASSERT_EQ(taken.size(), 3u);
    EXPECT_EQ(std::any_cast<int>(taken[0].output), 60);
    EXPECT_EQ(taken[0].steps, 1u);
    EXPECT_EQ(std::any_cast<int>(taken[1].output), 20);
    EXPECT_EQ(taken[1].steps, 4u);
    EXPECT_EQ(std::any_cast<int>(taken[2].output), 10);
    EXPECT_EQ(inlined_into.records.size(), 3u);
    EXPECT_FALSE(inlined_into.records.contains(4));
    EXPECT_FALSE(inlined_into.records.contains(2));
    EXPECT_FALSE(inlined_into.records.contains(1));
}

TEST_F(RecordInlinerTest, TheCallsRecordStillOwnsTheCalleesEvaluationAndWhatWasNotMoved) {
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, inlined);
    ASSERT_EQ(taken[0].evaluations.size(), 1u);
    EXPECT_EQ(taken[0].evaluations.front().get(), callee_evaluation);
    EXPECT_EQ(callee_evaluation->records.size(), 1u);
    EXPECT_EQ(std::any_cast<int>(callee_evaluation->records.at(50).output), 30);
}

TEST_F(RecordInlinerTest, WithNothingDuplicatedOrUnreadOnlyTheCallsRecordIsTaken) {
    const inlined_call plain{.copied = {{52, 100}}, .duplicated = {}, .erased = {}};
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, plain);
    ASSERT_EQ(taken.size(), 1u);
    EXPECT_EQ(taken[0].steps, 1u);
    EXPECT_EQ(inlined_into.records.size(), 4u);
    EXPECT_TRUE(inlined_into.records.contains(100));
    EXPECT_FALSE(inlined_into.records.contains(101));
}

TEST_F(RecordInlinerTest, ACalleeThatIsOnlyAParamMovesNoRecord) {
    const inlined_call to_argument{.copied = {}, .duplicated = {}, .erased = {2, 1}};
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, to_argument);
    EXPECT_EQ(taken.size(), 3u);
    EXPECT_EQ(inlined_into.records.size(), 1u);
    EXPECT_TRUE(inlined_into.records.contains(3));
    EXPECT_EQ(callee_evaluation->records.size(), 2u);
}

TEST_F(RecordInlinerTest, ACallRecordThatOwnsNoEvaluationThrowsInDebug) {
    inlined_into.records.emplace(9, record{.output = 1, .steps = 1, .evaluations = {}});
    EXPECT_THROW(sut.inline_records(inlined_into, 9, inlined), std::logic_error);
}

TEST_F(RecordInlinerTest, ACallRecordThatOwnsTwoEvaluationsThrowsInDebug) {
    inlined_into.records.at(4).evaluations.push_back(
        std::make_unique<evaluation>(evaluation{.expression = callee, .arguments = {}, .records = {}}));
    EXPECT_THROW(sut.inline_records(inlined_into, 4, inlined), std::logic_error);
}
