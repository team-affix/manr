#include <memory>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/record_inliner.hpp"

namespace {

// The caller's evaluation has records at the call 4 (false), at its read argument 3 (true) and at its unread arguments
// 2 (false) and 1 (true). The call's record owns the callee's evaluation, with records at the callee's nodes 50 (a
// param) and 52, which owns `deep`. The owners are 4 in the caller's evaluation and 52 in the callee's.
struct RecordInlinerTest : public ::testing::Test {
    record_inliner sut;

    std::shared_ptr<const expression> syntax =
        std::make_shared<const expression>(expression{.parameter_count = 0, .roots = {4}, .nodes = {}});
    std::shared_ptr<const expression> callee =
        std::make_shared<const expression>(expression{.parameter_count = 0, .roots = {52}, .nodes = {}});
    evaluation inlined_into{.expression = syntax, .arguments = {}, .records = {}, .owners = {}};
    evaluation* callee_evaluation = nullptr;
    evaluation* deep = nullptr;
    inlined_call inlined{.copied = {{52, 100}}, .duplicated = {{3, 101}}, .erased = {2, 1}};

    void SetUp() override {
        std::unique_ptr<evaluation> made =
            std::make_unique<evaluation>(evaluation{.expression = callee, .arguments = {}, .records = {}, .owners = {}});
        std::unique_ptr<evaluation> made_deep =
            std::make_unique<evaluation>(evaluation{.expression = callee, .arguments = {}, .records = {}, .owners = {}});
        callee_evaluation = made.get();
        deep = made_deep.get();
        made->records.emplace(50, record{.output = true, .steps = 0, .evaluations = {}});
        made->records.emplace(52, record{.output = false, .steps = 5, .evaluations = {}});
        made->records.at(52).evaluations.push_back(std::move(made_deep));
        inlined_into.records.emplace(1, record{.output = true, .steps = 0, .evaluations = {}});
        inlined_into.records.emplace(2, record{.output = false, .steps = 4, .evaluations = {}});
        inlined_into.records.emplace(3, record{.output = true, .steps = 0, .evaluations = {}});
        inlined_into.records.emplace(4, record{.output = false, .steps = 1, .evaluations = {}});
        made->owners.insert(52);
        inlined_into.records.at(4).evaluations.push_back(std::move(made));
        inlined_into.owners.insert(4);
    }
};

}

TEST_F(RecordInlinerTest, TheCalleesRecordsMoveIntoTheEvaluationUnderTheirCopiesIdsWithWhatTheyOwn) {
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, inlined);
    const record& moved = inlined_into.records.at(100);
    EXPECT_FALSE(moved.output);
    EXPECT_EQ(moved.steps, 5u);
    ASSERT_EQ(moved.evaluations.size(), 1u);
    EXPECT_EQ(moved.evaluations.front().get(), deep);
}

TEST_F(RecordInlinerTest, ADuplicatedArgumentNodeGetsItsArgumentsValueAndNoSteps) {
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, inlined);
    const record& duplicate = inlined_into.records.at(101);
    EXPECT_TRUE(duplicate.output);
    EXPECT_EQ(duplicate.steps, 0u);
    EXPECT_TRUE(duplicate.evaluations.empty());
    EXPECT_TRUE(inlined_into.records.at(3).output);
}

TEST_F(RecordInlinerTest, TheCallsRecordThenTheUnreadArgumentsRecordsAreTakenOut) {
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, inlined);
    ASSERT_EQ(taken.size(), 3u);
    EXPECT_FALSE(taken[0].output);
    EXPECT_EQ(taken[0].steps, 1u);
    EXPECT_FALSE(taken[1].output);
    EXPECT_EQ(taken[1].steps, 4u);
    EXPECT_TRUE(taken[2].output);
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
    EXPECT_TRUE(callee_evaluation->records.at(50).output);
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
    inlined_into.records.emplace(9, record{.output = true, .steps = 1, .evaluations = {}});
    EXPECT_THROW(sut.inline_records(inlined_into, 9, inlined), std::logic_error);
}

TEST_F(RecordInlinerTest, ACallRecordThatOwnsTwoEvaluationsThrowsInDebug) {
    inlined_into.records.at(4).evaluations.push_back(
        std::make_unique<evaluation>(evaluation{.expression = callee, .arguments = {}, .records = {}, .owners = {}}));
    EXPECT_THROW(sut.inline_records(inlined_into, 4, inlined), std::logic_error);
}

TEST_F(RecordInlinerTest, TheCallIsNoLongerAnOwnerAndACopyOfAnOwnerIsOne) {
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, inlined);
    EXPECT_EQ(inlined_into.owners, (std::set<node_id>{100}));
}

TEST_F(RecordInlinerTest, AnUnreadArgumentThatOwnedAnEvaluationIsNoLongerAnOwner) {
    inlined_into.records.at(2).evaluations.push_back(
        std::make_unique<evaluation>(evaluation{.expression = callee, .arguments = {}, .records = {}, .owners = {}}));
    inlined_into.owners.insert(2);
    const inlined_call plain_copy{.copied = {{50, 100}}, .duplicated = {}, .erased = {2, 1}};
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, plain_copy);
    EXPECT_TRUE(inlined_into.owners.empty());
}
