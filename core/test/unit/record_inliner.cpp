#include <memory>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/record_inliner.hpp"

namespace {


// Every evaluation has three rows. The caller's evaluation has records at the call 4 (0 0 1), at its read argument 3
// (1 1 0) and at its unread arguments 2 (0 1 1) and 1 (1 0 1). The call's record owns the callee's evaluation, with
// records at the callee's nodes 50 (a param, (1 1 0)) and 52 ((0 1 0)), which owns `deep`. The owners are 4 in the
// caller's evaluation and 52 in the callee's.
struct RecordInlinerTest : public ::testing::Test {
    record_inliner sut;

    std::shared_ptr<const expression> syntax =
        std::make_shared<const expression>(expression{.parameter_count = 0, .roots = {4}, .nodes = {}});
    std::shared_ptr<const expression> callee =
        std::make_shared<const expression>(expression{.parameter_count = 1, .roots = {52}, .nodes = {}});
    evaluation inlined_into{
        .expression = syntax, .arguments = columns{.row_count = 3, .bits = {}}, .records = {}, .owners = {}};
    evaluation* callee_evaluation = nullptr;
    evaluation* deep = nullptr;
    inlined_call inlined{.copied = {{52, 100}}, .duplicated = {{3, 101}}, .erased = {2, 1}};

    void SetUp() override {
        std::unique_ptr<evaluation> made =
            make_evaluation(columns{.row_count = 3, .bits = {bit_column::pack({true, true, false})}});
        std::unique_ptr<evaluation> made_deep =
            make_evaluation(columns{.row_count = 3, .bits = {bit_column::pack({false, true, false})}});
        callee_evaluation = made.get();
        deep = made_deep.get();
        made->records.emplace(50, record{.outputs = bit_column::pack({true, true, false}), .steps = 0,
                                         .evaluations = {}});
        made->records.emplace(52, record{.outputs = bit_column::pack({false, true, false}), .steps = 5,
                                         .evaluations = {}});
        made->records.at(52).evaluations.push_back(std::move(made_deep));
        inlined_into.records.emplace(1, record{.outputs = bit_column::pack({true, false, true}), .steps = 0,
                                               .evaluations = {}});
        inlined_into.records.emplace(2, record{.outputs = bit_column::pack({false, true, true}), .steps = 4,
                                               .evaluations = {}});
        inlined_into.records.emplace(3, record{.outputs = bit_column::pack({true, true, false}), .steps = 0,
                                               .evaluations = {}});
        inlined_into.records.emplace(4, record{.outputs = bit_column::pack({false, false, true}), .steps = 1,
                                               .evaluations = {}});
        made->owners.insert(52);
        inlined_into.records.at(4).evaluations.push_back(std::move(made));
        inlined_into.owners.insert(4);
    }
    std::unique_ptr<evaluation> make_evaluation(columns arguments) const {
        return std::make_unique<evaluation>(
            evaluation{.expression = callee, .arguments = std::move(arguments), .records = {}, .owners = {}});
    }
};

}

TEST_F(RecordInlinerTest, TheCalleesRecordsMoveIntoTheEvaluationUnderTheirCopiesIdsWithWhatTheyOwn) {
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, inlined);
    const record& moved = inlined_into.records.at(100);
    EXPECT_EQ(moved.outputs, bit_column::pack({false, true, false}));
    EXPECT_EQ(moved.steps, 5u);
    ASSERT_EQ(moved.evaluations.size(), 1u);
    EXPECT_EQ(moved.evaluations.front().get(), deep);
}

TEST_F(RecordInlinerTest, EveryCopiedRecordLandsUnderItsOwnCopysId) {
    const inlined_call both{.copied = {{52, 100}, {50, 102}}, .duplicated = {}, .erased = {2, 1}};
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, both);
    EXPECT_EQ(inlined_into.records.at(100).outputs, bit_column::pack({false, true, false}));
    EXPECT_EQ(inlined_into.records.at(100).steps, 5u);
    EXPECT_EQ(inlined_into.records.at(102).outputs, bit_column::pack({true, true, false}));
    EXPECT_EQ(inlined_into.records.at(102).steps, 0u);
}

TEST_F(RecordInlinerTest, ADuplicatedArgumentNodeGetsItsArgumentsWholeColumnAndNoSteps) {
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, inlined);
    const record& duplicate = inlined_into.records.at(101);
    EXPECT_EQ(duplicate.outputs, bit_column::pack({true, true, false}));
    EXPECT_EQ(duplicate.steps, 0u);
    EXPECT_TRUE(duplicate.evaluations.empty());
    EXPECT_EQ(inlined_into.records.at(3).outputs, bit_column::pack({true, true, false}));
}

TEST_F(RecordInlinerTest, EachDuplicateCopiesTheColumnOfItsOwnArgument) {
    const inlined_call twice{.copied = {{52, 100}}, .duplicated = {{3, 101}, {2, 102}, {3, 103}}, .erased = {1}};
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, twice);
    EXPECT_EQ(inlined_into.records.at(101).outputs, bit_column::pack({true, true, false}));
    EXPECT_EQ(inlined_into.records.at(102).outputs, bit_column::pack({false, true, true}));
    EXPECT_EQ(inlined_into.records.at(103).outputs, bit_column::pack({true, true, false}));
    EXPECT_EQ(inlined_into.records.at(102).steps, 0u);
    EXPECT_EQ(inlined_into.records.at(2).steps, 4u);
}

TEST_F(RecordInlinerTest, TheCallsRecordThenTheUnreadArgumentsRecordsAreTakenOut) {
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, inlined);
    ASSERT_EQ(taken.size(), 3u);
    EXPECT_EQ(taken[0].outputs, bit_column::pack({false, false, true}));
    EXPECT_EQ(taken[0].steps, 1u);
    EXPECT_EQ(taken[1].outputs, bit_column::pack({false, true, true}));
    EXPECT_EQ(taken[1].steps, 4u);
    EXPECT_EQ(taken[2].outputs, bit_column::pack({true, false, true}));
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
    EXPECT_EQ(callee_evaluation->records.at(50).outputs, bit_column::pack({true, true, false}));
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
    EXPECT_EQ(inlined_into.records.at(3).outputs, bit_column::pack({true, true, false}));
    EXPECT_EQ(callee_evaluation->records.size(), 2u);
}

TEST_F(RecordInlinerTest, ACallRecordThatOwnsNoEvaluationThrowsInDebug) {
    inlined_into.records.emplace(9, record{.outputs = bit_column::pack({true, false, false}), .steps = 1,
                                           .evaluations = {}});
    EXPECT_THROW(sut.inline_records(inlined_into, 9, inlined), std::logic_error);
}

TEST_F(RecordInlinerTest, ACallRecordThatOwnsTwoEvaluationsThrowsInDebug) {
    inlined_into.records.at(4).evaluations.push_back(make_evaluation(columns{.row_count = 3, .bits = {}}));
    EXPECT_THROW(sut.inline_records(inlined_into, 4, inlined), std::logic_error);
}

TEST_F(RecordInlinerTest, TheCallIsNoLongerAnOwnerAndACopyOfAnOwnerIsOne) {
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, inlined);
    EXPECT_EQ(inlined_into.owners, (std::set<node_id>{100}));
}

TEST_F(RecordInlinerTest, AnUnreadArgumentThatOwnedAnEvaluationIsNoLongerAnOwner) {
    inlined_into.records.at(2).evaluations.push_back(make_evaluation(columns{.row_count = 3, .bits = {}}));
    inlined_into.owners.insert(2);
    const inlined_call plain_copy{.copied = {{50, 100}}, .duplicated = {}, .erased = {2, 1}};
    const std::vector<record> taken = sut.inline_records(inlined_into, 4, plain_copy);
    EXPECT_TRUE(inlined_into.owners.empty());
}
