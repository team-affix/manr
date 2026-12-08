#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/reducer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockFindStep {
    MOCK_METHOD(std::optional<step>, find_step, (expression&), (const));
};
struct MockReplaceCut {
    MOCK_METHOD(cut_call, replace_cut, (replacement));
};
struct MockTryInlineCall {
    MOCK_METHOD(bool, try_inline_call, (expression&, node_id));
};

// The step finder gives `steps_left` steps, then nothing. Each step's cut is in `arm`, an expression other than the
// model, and is rooted at the number of steps given so far. The cut replacer answers each with a call node 100 above
// the cut's root and records the candidates it was handed.
struct ReducerTest : public ::testing::Test {
    NiceMock<MockFindStep> find_step;
    NiceMock<MockReplaceCut> replace_cut;
    NiceMock<MockTryInlineCall> try_inline_call;
    reducer<NiceMock<MockFindStep>, NiceMock<MockReplaceCut>, NiceMock<MockTryInlineCall>> sut{
        find_step, replace_cut, try_inline_call};

    expression model{.parameter_types = {}, .root = 1, .nodes = {}};
    expression arm{.parameter_types = {}, .root = 2, .nodes = {}};
    std::shared_ptr<const function_definition> candidate = std::make_shared<const function_definition>(
        function_definition{.name = "candidate", .function_type = nullptr, .callable = {}, .expression = nullptr});
    size_t steps_left;
    size_t steps_given;
    std::vector<std::shared_ptr<const function_definition>> replaced_candidates;

    void SetUp() override {
        steps_left = 2;
        steps_given = 0;
        ON_CALL(find_step, find_step(_)).WillByDefault([this](expression&) {
            if (steps_left == 0) return std::optional<step>();
            --steps_left;
            ++steps_given;
            return std::optional<step>(step{
                .replacement = replacement{.cut = cut{.expression = &arm, .root = steps_given, .frontier = {}},
                                           .region = cut_region{.interior = {}, .edges = {}, .reads_arguments = false},
                                           .candidate = candidate,
                                           .rows = {}},
                .gain = 1});
        });
        ON_CALL(replace_cut, replace_cut(_)).WillByDefault([this](replacement written) {
            replaced_candidates.push_back(written.candidate);
            return cut_call{.call_node = written.cut.root + 100, .param_nodes = {}};
        });
        ON_CALL(try_inline_call, try_inline_call(_, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(ReducerTest, AModelWithNoStepIsLeftAloneAndCountsNone) {
    steps_left = 0;
    EXPECT_CALL(find_step, find_step(Ref(model))).Times(1);
    EXPECT_CALL(replace_cut, replace_cut(_)).Times(0);
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_EQ(sut.reduce(model), 0u);
}

TEST_F(ReducerTest, StepsAreTakenUntilNoneIsFoundAndCounted) {
    steps_left = 3;
    EXPECT_CALL(find_step, find_step(Ref(model))).Times(4);
    EXPECT_EQ(sut.reduce(model), 3u);
}

TEST_F(ReducerTest, EachStepsReplacementIsWritten) {
    sut.reduce(model);
    ASSERT_EQ(replaced_candidates.size(), 2u);
    EXPECT_EQ(replaced_candidates[0], candidate);
    EXPECT_EQ(replaced_candidates[1], candidate);
}

TEST_F(ReducerTest, TheWrittenCallIsInlinedInTheCutsExpression) {
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(arm), 101));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(arm), 102));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), _)).Times(0);
    sut.reduce(model);
}

TEST_F(ReducerTest, EachStepIsFoundThenWrittenThenInlinedBeforeTheNext) {
    steps_left = 1;
    InSequence in_order;
    EXPECT_CALL(find_step, find_step(_));
    EXPECT_CALL(replace_cut, replace_cut(_));
    EXPECT_CALL(try_inline_call, try_inline_call(_, 101));
    EXPECT_CALL(find_step, find_step(_));
    sut.reduce(model);
}

TEST_F(ReducerTest, AStepWhoseCallIsNotInlinedStillCounts) {
    ON_CALL(try_inline_call, try_inline_call(_, _)).WillByDefault(Return(false));
    EXPECT_EQ(sut.reduce(model), 2u);
}
