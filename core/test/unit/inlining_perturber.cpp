#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/inlining_perturber.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockGetCallCount {
    MOCK_METHOD(size_t, get_call_count, (), (const));
};
struct MockGetCall {
    MOCK_METHOD((std::pair<expression*, node_id>), get_call, (size_t), (const));
};
struct MockGetCallers {
    MOCK_METHOD(size_t, get_callers, (const expression*), (const));
};
struct MockTryInlineCall {
    MOCK_METHOD(bool, try_inline_call, (expression&, node_id));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

using perturber_t = inlining_perturber<NiceMock<MockGetCallCount>, NiceMock<MockGetCall>, NiceMock<MockGetCallers>,
                                       NiceMock<MockTryInlineCall>, NiceMock<MockDraw>>;

// The store lists two calls of helpers, in `listed`: node 2 of the model, a call of `first_callee`, and node 7 of a
// helper's expression, a call of `second_callee`. By default each callee has one caller, the perturber inlines only
// calls of helpers called once, the first call is drawn and inlining succeeds.
struct InliningPerturberTest : public ::testing::Test {
    NiceMock<MockGetCallCount> get_call_count;
    NiceMock<MockGetCall> get_call;
    NiceMock<MockGetCallers> get_callers;
    NiceMock<MockTryInlineCall> try_inline_call;
    NiceMock<MockDraw> draw;
    perturber_t sut{get_call_count, get_call, get_callers, try_inline_call, draw, false};
    perturber_t shared_sut{get_call_count, get_call, get_callers, try_inline_call, draw, true};

    std::shared_ptr<expression> first_callee_expression =
        std::make_shared<expression>(expression{.parameter_count = 0, .roots = {}, .nodes = {}});
    std::shared_ptr<expression> second_callee_expression =
        std::make_shared<expression>(expression{.parameter_count = 0, .roots = {}, .nodes = {}});
    std::shared_ptr<const function_definition> first_callee = std::make_shared<const function_definition>(
        function_definition{.name = "first", .parameter_count = 0, .callable = {}, .expression = first_callee_expression});
    std::shared_ptr<const function_definition> second_callee = std::make_shared<const function_definition>(
        function_definition{
            .name = "second", .parameter_count = 0, .callable = {}, .expression = second_callee_expression});
    expression model{.parameter_count = 1,
                     .roots = {2},
                     .nodes = {{2, node{.content = node::call{.definition = first_callee, .children = {}}}}}};
    expression helper{.parameter_count = 1,
                      .roots = {7},
                      .nodes = {{7, node{.content = node::call{.definition = second_callee, .children = {}}}}}};
    std::vector<std::pair<expression*, node_id>> listed{{&model, 2}, {&helper, 7}};

    void SetUp() override {
        ON_CALL(get_call_count, get_call_count()).WillByDefault([this]() { return listed.size(); });
        ON_CALL(get_call, get_call(_)).WillByDefault([this](size_t index) { return listed.at(index); });
        ON_CALL(draw, draw(_)).WillByDefault(Return(0));
        ON_CALL(try_inline_call, try_inline_call(_, _)).WillByDefault(Return(true));
        ON_CALL(get_callers, get_callers(_)).WillByDefault(Return(1));
    }
};

}

TEST_F(InliningPerturberTest, OneCallIsDrawnUniformlyOutOfEveryListedCall) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_CALL(get_call, get_call(1)).WillOnce(Return(std::pair<expression*, node_id>{&helper, 7}));
    sut.perturb_inlining(model);
}

TEST_F(InliningPerturberTest, ACallOfTheModelIsInlinedInTheModel) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(0));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), 2)).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, ACallInAHelperIsInlinedInThatHelper) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(helper), 7)).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, TheCallComesFromTheStoreWhateverExpressionIsPassed) {
    expression other{.parameter_count = 0, .roots = {}, .nodes = {}};
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), 2)).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_inlining(other));
}

TEST_F(InliningPerturberTest, ACallTheInlinerRefusesReturnsFalse) {
    ON_CALL(try_inline_call, try_inline_call(_, _)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, AnEmptyCallListReturnsFalseAndDrawsNothing) {
    listed.clear();
    EXPECT_CALL(draw, draw(_)).Times(0);
    EXPECT_CALL(get_call, get_call(_)).Times(0);
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_FALSE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, TheCallersOfTheDrawnCallsCalleeAreRead) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_CALL(get_callers, get_callers(second_callee_expression.get())).WillOnce(Return(1));
    EXPECT_TRUE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, ACallOfASharedHelperIsNotInlinedWhenOnlyHelpersCalledOnceAre) {
    ON_CALL(get_callers, get_callers(first_callee_expression.get())).WillByDefault(Return(2));
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_FALSE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, ACallOfAHelperCalledOnceIsNotInlinedWhenOnlySharedHelpersAre) {
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_FALSE(shared_sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, ACallOfASharedHelperIsInlinedWhenSharedHelpersAre) {
    ON_CALL(get_callers, get_callers(first_callee_expression.get())).WillByDefault(Return(2));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), 2)).WillOnce(Return(true));
    EXPECT_TRUE(shared_sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, AHelperWithManyCallersIsShared) {
    ON_CALL(get_callers, get_callers(_)).WillByDefault(Return(5));
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(helper), 7)).WillOnce(Return(true));
    EXPECT_TRUE(shared_sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, ARefusedSharedInliningReturnsFalse) {
    ON_CALL(get_callers, get_callers(_)).WillByDefault(Return(2));
    ON_CALL(try_inline_call, try_inline_call(_, _)).WillByDefault(Return(false));
    EXPECT_FALSE(shared_sut.perturb_inlining(model));
}
