#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/single_call_inliner.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockFindHelpers {
    MOCK_METHOD(definitions_t, find_helpers, (const expression&), (const));
};
struct MockTryInlineCall {
    MOCK_METHOD(bool, try_inline_call, (expression&, node_id));
};

// `first` and `second` are helpers that read their argument; `primitive` has no expression. The helper finder and
// the inliner are scripted per test: an inlining is played by rewriting the model's nodes as the real one would.
struct SingleCallInlinerTest : public ::testing::Test {
    NiceMock<MockFindHelpers> find_helpers;
    NiceMock<MockTryInlineCall> try_inline_call;
    single_call_inliner<NiceMock<MockFindHelpers>, NiceMock<MockTryInlineCall>> sut{find_helpers, try_inline_call};

    std::shared_ptr<const function_definition> primitive = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> second = std::make_shared<const function_definition>(function_definition{
        .name = "second",
        .parameter_count = 1,
        .callable = {},
        .expression = std::make_shared<expression>(expression{
            .parameter_count = 1, .roots = {20}, .nodes = {{20, node{.content = node::param{.index = 0}}}}})});
    std::shared_ptr<const function_definition> first = std::make_shared<const function_definition>(function_definition{
        .name = "first",
        .parameter_count = 1,
        .callable = {},
        .expression = std::make_shared<expression>(expression{
            .parameter_count = 1,
            .roots = {10},
            .nodes = {{10, node{.content = node::call{.definition = second, .children = {11}}}},
                      {11, node{.content = node::param{.index = 0}}}}})});

    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};

    static node call_node(std::shared_ptr<const function_definition> definition, std::vector<node_id> children) {
        return node{.content = node::call{.definition = std::move(definition), .children = std::move(children)}};
    }
    static node param_node(size_t index) {
        return node{.content = node::param{.index = index}};
    }
};

}

TEST_F(SingleCallInlinerTest, AModelWithNoHelperInlinesNothing) {
    model.nodes = {{1, call_node(primitive, {2})}, {2, param_node(0)}};
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_EQ(sut.inline_single_calls(model), 0u);
}

TEST_F(SingleCallInlinerTest, AHelperCalledOnceIsInlinedAtItsCall) {
    model.nodes = {{1, call_node(second, {2})}, {2, param_node(0)}};
    EXPECT_CALL(find_helpers, find_helpers(Ref(model)))
        .WillOnce(Return(definitions_t{second}))
        .WillOnce(Return(definitions_t{}));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), 1)).WillOnce([](expression& caller, node_id) {
        caller.nodes.erase(1);
        caller.roots = {2};
        return true;
    });
    EXPECT_EQ(sut.inline_single_calls(model), 1u);
}

TEST_F(SingleCallInlinerTest, AHelperCalledTwiceIsLeftAlone) {
    model.roots = {1, 3};
    model.nodes = {{1, call_node(second, {2})}, {2, param_node(0)}, {3, call_node(second, {4})}, {4, param_node(0)}};
    ON_CALL(find_helpers, find_helpers(_)).WillByDefault(Return(definitions_t{second}));
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_EQ(sut.inline_single_calls(model), 0u);
}

TEST_F(SingleCallInlinerTest, CallsInsideHelpersCountTowardTheCallsOfTheHelperTheyName) {
    model.roots = {1, 3};
    model.nodes = {{1, call_node(first, {2})}, {2, param_node(0)}, {3, call_node(second, {4})}, {4, param_node(0)}};
    EXPECT_CALL(find_helpers, find_helpers(_))
        .WillOnce(Return(definitions_t{first, second}))
        .WillOnce(Return(definitions_t{second}));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), 1)).WillOnce([this](expression& caller, node_id) {
        caller.nodes.erase(1);
        caller.nodes.emplace(5, call_node(second, {2}));
        caller.roots = {5, 3};
        return true;
    });
    EXPECT_CALL(try_inline_call, try_inline_call(_, 20)).Times(0);
    EXPECT_CALL(try_inline_call, try_inline_call(_, 10)).Times(0);
    EXPECT_EQ(sut.inline_single_calls(model), 1u);
}

TEST_F(SingleCallInlinerTest, AHelperCalledOnceInsideAnotherHelperIsInlinedThere) {
    model.roots = {1, 3};
    model.nodes = {{1, call_node(first, {2})}, {2, param_node(0)}, {3, call_node(first, {4})}, {4, param_node(0)}};
    EXPECT_CALL(find_helpers, find_helpers(_))
        .WillOnce(Return(definitions_t{first, second}))
        .WillOnce(Return(definitions_t{first}));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(*first->expression), 10)).WillOnce([](expression& caller, node_id) {
        caller.nodes.erase(10);
        caller.roots = {11};
        return true;
    });
    EXPECT_EQ(sut.inline_single_calls(model), 1u);
}

TEST_F(SingleCallInlinerTest, InliningRepeatsUntilNoHelperIsCalledOnce) {
    model.roots = {1, 3};
    model.nodes = {{1, call_node(first, {2})}, {2, param_node(0)}, {3, call_node(second, {4})},
                   {4, call_node(second, {5})}, {5, param_node(0)}};
    EXPECT_CALL(find_helpers, find_helpers(_))
        .WillOnce(Return(definitions_t{}))
        .WillOnce(Return(definitions_t{}))
        .WillOnce(Return(definitions_t{}));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), 1)).WillOnce([](expression& caller, node_id) {
        caller.nodes.erase(1);
        caller.nodes.erase(3);
        caller.roots = {2, 4};
        return true;
    });
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), 4)).WillOnce([](expression& caller, node_id) {
        caller.nodes.erase(4);
        caller.roots = {2, 5};
        return true;
    });
    EXPECT_EQ(sut.inline_single_calls(model), 2u);
}

TEST_F(SingleCallInlinerTest, ACallTheInlinerRefusesIsNotCountedAndEndsTheRepetition) {
    model.nodes = {{1, call_node(second, {2})}, {2, param_node(0)}};
    EXPECT_CALL(find_helpers, find_helpers(_)).WillOnce(Return(definitions_t{second}));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), 1)).WillOnce(Return(false));
    EXPECT_EQ(sut.inline_single_calls(model), 0u);
}
