#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/inlining_perturber.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockFindExpressions {
    MOCK_METHOD(std::vector<expression*>, find_expressions, (expression&, const std::vector<node_id>&), (const));
};
struct MockTryInlineCall {
    MOCK_METHOD(bool, try_inline_call, (expression&, node_id));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// The model is not(h(x0)) at nodes 1..3; the helper `h` is g(not(x0)) at nodes 5..7, calling the helper `g` (whose
// syntax is never looked at). So the calls of helpers are model node 2 and helper node 7; `not` is a primitive.
struct InliningPerturberTest : public ::testing::Test {
    NiceMock<MockFindExpressions> find_expressions;
    NiceMock<MockTryInlineCall> try_inline_call;
    NiceMock<MockDraw> draw;
    inlining_perturber<NiceMock<MockFindExpressions>, NiceMock<MockTryInlineCall>, NiceMock<MockDraw>> sut{
        find_expressions, try_inline_call, draw};

    std::shared_ptr<const function_definition> not_definition = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> g_definition = std::make_shared<const function_definition>(
        function_definition{.name = "g",
                            .parameter_count = 1,
                            .callable = {},
                            .expression = std::make_shared<expression>(
                                expression{.parameter_count = 1, .roots = {}, .nodes = {}})});
    std::shared_ptr<expression> h_syntax = std::make_shared<expression>(expression{
        .parameter_count = 1,
        .roots = {7},
        .nodes = {{5, node{.content = node::param{.index = 0}}},
                  {6, node{.content = node::call{.definition = not_definition, .children = {5}}}},
                  {7, node{.content = node::call{.definition = g_definition, .children = {6}}}}}});
    std::shared_ptr<const function_definition> h_definition = std::make_shared<const function_definition>(
        function_definition{.name = "h", .parameter_count = 1, .callable = {}, .expression = h_syntax});
    expression model{.parameter_count = 1,
                     .roots = {3},
                     .nodes = {{1, node{.content = node::param{.index = 0}}},
                               {2, node{.content = node::call{.definition = h_definition, .children = {1}}}},
                               {3, node{.content = node::call{.definition = not_definition, .children = {2}}}}}};

    void SetUp() override {
        ON_CALL(find_expressions, find_expressions(_, _))
            .WillByDefault(Return(std::vector<expression*>{&model, h_syntax.get()}));
        ON_CALL(draw, draw(_)).WillByDefault(Return(0));
        ON_CALL(try_inline_call, try_inline_call(_, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(InliningPerturberTest, TheExpressionsSearchedAreTheModelAndEveryHelperWithNothingIgnored) {
    EXPECT_CALL(find_expressions, find_expressions(Ref(model), Eq(std::vector<node_id>{})))
        .WillOnce(Return(std::vector<expression*>{&model}));
    sut.perturb_inlining(model);
}

TEST_F(InliningPerturberTest, OnlyCallsOfHelpersAcrossEveryExpressionAreDrawnFrom) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(0));
    sut.perturb_inlining(model);
}

TEST_F(InliningPerturberTest, TheFirstCallDrawnIsTheModelsInNodeOrder) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(0));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), 2)).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, ACallInAHelperIsInlinedInThatHelper) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(*h_syntax), 7)).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, ACallTheInlinerRefusesReturnsFalse) {
    ON_CALL(try_inline_call, try_inline_call(_, _)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_inlining(model));
}

TEST_F(InliningPerturberTest, AModelCallingNoHelperIsLeftAlone) {
    model.nodes.at(2) = node{.content = node::call{.definition = not_definition, .children = {1}}};
    ON_CALL(find_expressions, find_expressions(_, _)).WillByDefault(Return(std::vector<expression*>{&model}));
    EXPECT_CALL(draw, draw(_)).Times(0);
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_FALSE(sut.perturb_inlining(model));
}
