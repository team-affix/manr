#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/syntax_inliner.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;

struct MockMakeId {
    MOCK_METHOD(node_id, make_id, ());
};
struct MockReplaceNode {
    MOCK_METHOD(void, replace_node, (expression&, node_id, node_id));
};
struct MockIndexNode {
    MOCK_METHOD(void, index_node, (expression&, node_id));
};
struct MockUnindexNode {
    MOCK_METHOD(void, unindex_node, (expression&, node_id));
};
struct MockWarmNeighbourhood {
    MOCK_METHOD(void, warm_neighbourhood, (const expression&, node_id));
};

// The caller is f(c(g(p0), p1), p1) over nodes: 1 = p0, 2 = g(1), 3 = p1, 4 = c(2, 3), 5 = p1, 6 = f(4, 5), where c
// is the callee and t a primitive taking nothing. Each test fills the callee's expression over nodes 50 and up. New IDs start at 100.
struct SyntaxInlinerTest : public ::testing::Test {
    NiceMock<MockMakeId> make_id;
    NiceMock<MockReplaceNode> replace_node;
    NiceMock<MockIndexNode> index_node;
    NiceMock<MockUnindexNode> unindex_node;
    NiceMock<MockWarmNeighbourhood> warm_neighbourhood;
    syntax_inliner<NiceMock<MockMakeId>, NiceMock<MockReplaceNode>, NiceMock<MockIndexNode>,
                   NiceMock<MockUnindexNode>, NiceMock<MockWarmNeighbourhood>>
        sut{make_id, replace_node, index_node, unindex_node, warm_neighbourhood};

    std::shared_ptr<expression> callee_expression =
        std::make_shared<expression>(expression{.parameter_count = 2, .roots = {0}, .nodes = {}});
    std::shared_ptr<const function_definition> named = make_named("f", nullptr);
    std::shared_ptr<const function_definition> truth = make_named("t", nullptr);
    std::shared_ptr<const function_definition> callee = make_named("c", callee_expression);
    expression caller{.parameter_count = 2,
                      .roots = {6},
                      .nodes = {{1, node{.content = node::param{.index = 0}}},
                                {2, node{.content = node::call{.definition = named, .children = {1}}}},
                                {3, node{.content = node::param{.index = 1}}},
                                {4, node{.content = node::call{.definition = callee, .children = {2, 3}}}},
                                {5, node{.content = node::param{.index = 1}}},
                                {6, node{.content = node::call{.definition = named, .children = {4, 5}}}}}};
    expression caller_before = caller;
    node_id next_id = 100;

    std::shared_ptr<const function_definition> make_named(const char* name, std::shared_ptr<expression> syntax) const {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .parameter_count = 0, .callable = {}, .expression = syntax});
    }
    void SetUp() override {
        ON_CALL(make_id, make_id()).WillByDefault([this]() { return next_id++; });
    }
    void set_callee(node_id root, std::map<node_id, node> nodes) {
        callee_expression->roots = {root};
        callee_expression->nodes = std::move(nodes);
    }
    const std::vector<node_id>& children(node_id id) const {
        return std::get<node::call>(caller.nodes.at(id).content).children;
    }
};

}

TEST_F(SyntaxInlinerTest, ACallToAPrimitiveIsRefusedAndNothingChanges) {
    EXPECT_CALL(make_id, make_id()).Times(0);
    EXPECT_CALL(index_node, index_node(_, _)).Times(0);
    EXPECT_CALL(unindex_node, unindex_node(_, _)).Times(0);
    EXPECT_CALL(replace_node, replace_node(_, _, _)).Times(0);
    EXPECT_CALL(warm_neighbourhood, warm_neighbourhood(_, _)).Times(0);
    EXPECT_FALSE(sut.try_inline_syntax(caller, 2).has_value());
    EXPECT_EQ(caller, caller_before);
}

TEST_F(SyntaxInlinerTest, CopiesOfTheCalleesNodesTakeTheCallsSlotOverTheArguments) {
    // c(a, b) = g(b, a)
    set_callee(52, {{50, node{.content = node::param{.index = 1}}},
                    {51, node{.content = node::param{.index = 0}}},
                    {52, node{.content = node::call{.definition = named, .children = {50, 51}}}}});
    EXPECT_CALL(replace_node, replace_node(Ref(caller), 4, 100)).Times(1);
    const std::optional<inlined_call> inlined = sut.try_inline_syntax(caller, 4);
    ASSERT_TRUE(inlined.has_value());
    EXPECT_EQ(inlined.value().copied, (std::vector<std::pair<node_id, node_id>>{{52, 100}}));
    EXPECT_TRUE(inlined.value().duplicated.empty());
    EXPECT_TRUE(inlined.value().erased.empty());
    EXPECT_EQ(children(100), (std::vector<node_id>{3, 2}));
    EXPECT_FALSE(caller.nodes.contains(4));
    EXPECT_EQ(caller.nodes.size(), 6u);
}

TEST_F(SyntaxInlinerTest, TheCalleeIsLeftAsItIs) {
    set_callee(52, {{50, node{.content = node::param{.index = 1}}},
                    {51, node{.content = node::param{.index = 0}}},
                    {52, node{.content = node::call{.definition = named, .children = {50, 51}}}}});
    const expression callee_before = *callee_expression;
    ASSERT_TRUE(sut.try_inline_syntax(caller, 4).has_value());
    EXPECT_EQ(*callee_expression, callee_before);
}

TEST_F(SyntaxInlinerTest, LeafCallsAndNestedCallsAreCopiedParentsFirst) {
    // c(a, b) = g(t(), g(a, b))
    set_callee(54, {{50, node{.content = node::call{.definition = truth, .children = {}}}},
                    {51, node{.content = node::param{.index = 0}}},
                    {52, node{.content = node::param{.index = 1}}},
                    {53, node{.content = node::call{.definition = named, .children = {51, 52}}}},
                    {54, node{.content = node::call{.definition = named, .children = {50, 53}}}}});
    EXPECT_CALL(replace_node, replace_node(Ref(caller), 4, 100)).Times(1);
    const std::optional<inlined_call> inlined = sut.try_inline_syntax(caller, 4);
    ASSERT_TRUE(inlined.has_value());
    EXPECT_EQ(inlined.value().copied, (std::vector<std::pair<node_id, node_id>>{{54, 100}, {50, 101}, {53, 102}}));
    EXPECT_EQ(children(100), (std::vector<node_id>{101, 102}));
    EXPECT_EQ(children(102), (std::vector<node_id>{2, 3}));
    EXPECT_EQ(caller.nodes.at(101), (node{.content = node::call{.definition = truth, .children = {}}}));
}

TEST_F(SyntaxInlinerTest, AnArgumentNoParamReadsIsErasedWholeParentsFirst) {
    // c(a, b) = g(b)
    set_callee(51, {{50, node{.content = node::param{.index = 1}}},
                    {51, node{.content = node::call{.definition = named, .children = {50}}}}});
    const std::optional<inlined_call> inlined = sut.try_inline_syntax(caller, 4);
    ASSERT_TRUE(inlined.has_value());
    EXPECT_EQ(inlined.value().erased, (std::vector<node_id>{2, 1}));
    EXPECT_FALSE(caller.nodes.contains(1));
    EXPECT_FALSE(caller.nodes.contains(2));
    EXPECT_FALSE(caller.nodes.contains(4));
    EXPECT_EQ(caller.nodes.size(), 4u);
}

TEST_F(SyntaxInlinerTest, EveryUnreadArgumentIsErasedInTheArgumentsOrder) {
    // c(a, b) = t()
    set_callee(50, {{50, node{.content = node::call{.definition = truth, .children = {}}}}});
    EXPECT_CALL(replace_node, replace_node(Ref(caller), 4, 100)).Times(1);
    const std::optional<inlined_call> inlined = sut.try_inline_syntax(caller, 4);
    ASSERT_TRUE(inlined.has_value());
    EXPECT_EQ(inlined.value().copied, (std::vector<std::pair<node_id, node_id>>{{50, 100}}));
    EXPECT_EQ(inlined.value().erased, (std::vector<node_id>{2, 1, 3}));
    EXPECT_EQ(caller.nodes.size(), 3u);
}

TEST_F(SyntaxInlinerTest, ACalleeThatIsOnlyAParamInlinesToItsArgument) {
    // c(a, b) = a
    set_callee(50, {{50, node{.content = node::param{.index = 0}}}});
    EXPECT_CALL(make_id, make_id()).Times(0);
    EXPECT_CALL(replace_node, replace_node(Ref(caller), 4, 2)).Times(1);
    const std::optional<inlined_call> inlined = sut.try_inline_syntax(caller, 4);
    ASSERT_TRUE(inlined.has_value());
    EXPECT_TRUE(inlined.value().copied.empty());
    EXPECT_TRUE(inlined.value().duplicated.empty());
    EXPECT_EQ(inlined.value().erased, (std::vector<node_id>{3}));
    EXPECT_EQ(caller.nodes.size(), 4u);
}

TEST_F(SyntaxInlinerTest, ACallWithNoArgumentsInlinesTheCalleeAlone) {
    // The caller's node 8 is d(), with d() = t().
    const std::shared_ptr<expression> nullary =
        std::make_shared<expression>(expression{.parameter_count = 0, .roots = {60},
                                                .nodes = {{60, node{.content = node::call{.definition = truth, .children = {}}}}}});
    caller.nodes.emplace(8, node{.content = node::call{.definition = make_named("d", nullary), .children = {}}});
    EXPECT_CALL(replace_node, replace_node(Ref(caller), 8, 100)).Times(1);
    const std::optional<inlined_call> inlined = sut.try_inline_syntax(caller, 8);
    ASSERT_TRUE(inlined.has_value());
    EXPECT_EQ(inlined.value().copied, (std::vector<std::pair<node_id, node_id>>{{60, 100}}));
    EXPECT_TRUE(inlined.value().erased.empty());
    EXPECT_FALSE(caller.nodes.contains(8));
    EXPECT_EQ(caller.nodes.at(100), (node{.content = node::call{.definition = truth, .children = {}}}));
}

TEST_F(SyntaxInlinerTest, AParamReadTwiceGetsACopyOfAnArgumentThatIsAParamAndTheLastReadTakesTheArgument) {
    // c(a, b) = g(b, b): b's argument is node 3, a param.
    set_callee(52, {{50, node{.content = node::param{.index = 1}}},
                    {51, node{.content = node::param{.index = 1}}},
                    {52, node{.content = node::call{.definition = named, .children = {50, 51}}}}});
    const std::optional<inlined_call> inlined = sut.try_inline_syntax(caller, 4);
    ASSERT_TRUE(inlined.has_value());
    EXPECT_EQ(inlined.value().duplicated, (std::vector<std::pair<node_id, node_id>>{{3, 101}}));
    EXPECT_EQ(children(100), (std::vector<node_id>{101, 3}));
    EXPECT_EQ(caller.nodes.at(101), (node{.content = node::param{.index = 1}}));
    EXPECT_EQ(inlined.value().erased, (std::vector<node_id>{2, 1}));
}

TEST_F(SyntaxInlinerTest, AParamReadThreeTimesGetsTwoCopiesOfItsArgument) {
    // c(a, b) = g(b, g(b, b))
    set_callee(54, {{50, node{.content = node::param{.index = 1}}},
                    {51, node{.content = node::param{.index = 1}}},
                    {52, node{.content = node::param{.index = 1}}},
                    {53, node{.content = node::call{.definition = named, .children = {51, 52}}}},
                    {54, node{.content = node::call{.definition = named, .children = {50, 53}}}}});
    const std::optional<inlined_call> inlined = sut.try_inline_syntax(caller, 4);
    ASSERT_TRUE(inlined.has_value());
    EXPECT_EQ(inlined.value().copied, (std::vector<std::pair<node_id, node_id>>{{54, 100}, {53, 102}}));
    EXPECT_EQ(inlined.value().duplicated, (std::vector<std::pair<node_id, node_id>>{{3, 101}, {3, 103}}));
    EXPECT_EQ(children(100), (std::vector<node_id>{101, 102}));
    EXPECT_EQ(children(102), (std::vector<node_id>{103, 3}));
    EXPECT_EQ(caller.nodes.at(103), (node{.content = node::param{.index = 1}}));
}

TEST_F(SyntaxInlinerTest, AParamReadTwiceWhoseArgumentIsAComputationIsRefusedAndNothingChanges) {
    // c(a, b) = g(a, a): a's argument is node 2, a call.
    set_callee(52, {{50, node{.content = node::param{.index = 0}}},
                    {51, node{.content = node::param{.index = 0}}},
                    {52, node{.content = node::call{.definition = named, .children = {50, 51}}}}});
    EXPECT_CALL(make_id, make_id()).Times(0);
    EXPECT_CALL(replace_node, replace_node(_, _, _)).Times(0);
    EXPECT_CALL(index_node, index_node(_, _)).Times(0);
    EXPECT_CALL(unindex_node, unindex_node(_, _)).Times(0);
    EXPECT_CALL(warm_neighbourhood, warm_neighbourhood(_, _)).Times(0);
    EXPECT_FALSE(sut.try_inline_syntax(caller, 4).has_value());
    EXPECT_EQ(caller, caller_before);
}

TEST_F(SyntaxInlinerTest, AParamReadTwiceWhoseArgumentIsALeafCallIsRefusedAndNothingChanges) {
    // The caller's node 9 is c(t(), p1), with c(a, b) = g(a, a).
    set_callee(52, {{50, node{.content = node::param{.index = 0}}},
                    {51, node{.content = node::param{.index = 0}}},
                    {52, node{.content = node::call{.definition = named, .children = {50, 51}}}}});
    caller.nodes.emplace(8, node{.content = node::call{.definition = truth, .children = {}}});
    caller.nodes.emplace(9, node{.content = node::call{.definition = callee, .children = {8, 5}}});
    const expression extended = caller;
    EXPECT_CALL(replace_node, replace_node(_, _, _)).Times(0);
    EXPECT_FALSE(sut.try_inline_syntax(caller, 9).has_value());
    EXPECT_EQ(caller, extended);
}

TEST_F(SyntaxInlinerTest, EveryCopyIsIndexedInTheCallerOnceItIsThereChildrenFirst) {
    // c(a, b) = g(t(), g(a, b))
    set_callee(54, {{50, node{.content = node::call{.definition = truth, .children = {}}}},
                    {51, node{.content = node::param{.index = 0}}},
                    {52, node{.content = node::param{.index = 1}}},
                    {53, node{.content = node::call{.definition = named, .children = {51, 52}}}},
                    {54, node{.content = node::call{.definition = named, .children = {50, 53}}}}});
    InSequence order;
    EXPECT_CALL(index_node, index_node(Ref(caller), 101)).WillOnce([](expression& e, node_id) {
        EXPECT_TRUE(e.nodes.contains(101));
    });
    EXPECT_CALL(index_node, index_node(Ref(caller), 102)).WillOnce([](expression& e, node_id) {
        EXPECT_TRUE(e.nodes.contains(102));
    });
    EXPECT_CALL(index_node, index_node(Ref(caller), 100)).WillOnce([](expression& e, node_id) {
        EXPECT_TRUE(e.nodes.contains(100));
    });
    ASSERT_TRUE(sut.try_inline_syntax(caller, 4).has_value());
}

TEST_F(SyntaxInlinerTest, ADuplicatedArgumentIsIndexedAndTheArgumentTakenAsItIsIsNot) {
    // c(a, b) = g(b, b): b's argument is node 3, a param.
    set_callee(52, {{50, node{.content = node::param{.index = 1}}},
                    {51, node{.content = node::param{.index = 1}}},
                    {52, node{.content = node::call{.definition = named, .children = {50, 51}}}}});
    EXPECT_CALL(index_node, index_node(_, _)).Times(0);
    EXPECT_CALL(index_node, index_node(Ref(caller), 101)).Times(1);
    EXPECT_CALL(index_node, index_node(Ref(caller), 100)).Times(1);
    ASSERT_TRUE(sut.try_inline_syntax(caller, 4).has_value());
}

TEST_F(SyntaxInlinerTest, TheCallNodeThenEachErasedNodeIsUnindexedWhileStillInTheCallerAfterEveryIndex) {
    // c(a, b) = t(): the call, then the unread arguments g(p0) and p1.
    set_callee(50, {{50, node{.content = node::call{.definition = truth, .children = {}}}}});
    InSequence order;
    EXPECT_CALL(index_node, index_node(Ref(caller), 100));
    EXPECT_CALL(replace_node, replace_node(Ref(caller), 4, 100));
    EXPECT_CALL(unindex_node, unindex_node(Ref(caller), 4)).WillOnce([](expression& e, node_id) {
        EXPECT_TRUE(e.nodes.contains(4));
    });
    EXPECT_CALL(unindex_node, unindex_node(Ref(caller), 2)).WillOnce([](expression& e, node_id) {
        EXPECT_FALSE(e.nodes.contains(4));
        EXPECT_TRUE(e.nodes.contains(2));
    });
    EXPECT_CALL(unindex_node, unindex_node(Ref(caller), 1)).WillOnce([](expression& e, node_id) {
        EXPECT_TRUE(e.nodes.contains(1));
    });
    EXPECT_CALL(unindex_node, unindex_node(Ref(caller), 3)).WillOnce([](expression& e, node_id) {
        EXPECT_TRUE(e.nodes.contains(3));
    });
    ASSERT_TRUE(sut.try_inline_syntax(caller, 4).has_value());
}

TEST_F(SyntaxInlinerTest, ACalleeThatIsOnlyAParamIndexesNothingAndUnindexesTheCall) {
    // c(a, b) = a
    set_callee(50, {{50, node{.content = node::param{.index = 0}}}});
    EXPECT_CALL(index_node, index_node(_, _)).Times(0);
    EXPECT_CALL(unindex_node, unindex_node(_, _)).Times(0);
    EXPECT_CALL(unindex_node, unindex_node(Ref(caller), 4)).Times(1);
    EXPECT_CALL(unindex_node, unindex_node(Ref(caller), 3)).Times(1);
    ASSERT_TRUE(sut.try_inline_syntax(caller, 4).has_value());
}

TEST_F(SyntaxInlinerTest, TheInlinedRootAloneIsWarmedOnce) {
    // c(a, b) = g(t(), g(a, b))
    set_callee(54, {{50, node{.content = node::call{.definition = truth, .children = {}}}},
                    {51, node{.content = node::param{.index = 0}}},
                    {52, node{.content = node::param{.index = 1}}},
                    {53, node{.content = node::call{.definition = named, .children = {51, 52}}}},
                    {54, node{.content = node::call{.definition = named, .children = {50, 53}}}}});
    EXPECT_CALL(warm_neighbourhood, warm_neighbourhood(_, _)).Times(0);
    EXPECT_CALL(warm_neighbourhood, warm_neighbourhood(Ref(caller), 100)).Times(1);
    ASSERT_TRUE(sut.try_inline_syntax(caller, 4).has_value());
}

TEST_F(SyntaxInlinerTest, TheInlinedRootIsWarmedOnceItHasTakenTheCallsSlotAndBeforeTheCallIsUnindexed) {
    // c(a, b) = t(): the call, then the unread arguments g(p0) and p1.
    set_callee(50, {{50, node{.content = node::call{.definition = truth, .children = {}}}}});
    InSequence order;
    EXPECT_CALL(index_node, index_node(Ref(caller), 100));
    EXPECT_CALL(replace_node, replace_node(Ref(caller), 4, 100));
    EXPECT_CALL(warm_neighbourhood, warm_neighbourhood(Ref(caller), 100)).WillOnce([this](const expression&, node_id) {
        EXPECT_TRUE(caller.nodes.contains(100));
        EXPECT_TRUE(caller.nodes.contains(4));
    });
    EXPECT_CALL(unindex_node, unindex_node(Ref(caller), 4));
    EXPECT_CALL(unindex_node, unindex_node(Ref(caller), 2));
    EXPECT_CALL(unindex_node, unindex_node(Ref(caller), 1));
    EXPECT_CALL(unindex_node, unindex_node(Ref(caller), 3));
    ASSERT_TRUE(sut.try_inline_syntax(caller, 4).has_value());
}

TEST_F(SyntaxInlinerTest, ACalleeThatIsOnlyAParamWarmsTheArgumentThatTakesTheCallsSlot) {
    // c(a, b) = a
    set_callee(50, {{50, node{.content = node::param{.index = 0}}}});
    InSequence order;
    EXPECT_CALL(replace_node, replace_node(Ref(caller), 4, 2));
    EXPECT_CALL(warm_neighbourhood, warm_neighbourhood(Ref(caller), 2));
    EXPECT_CALL(unindex_node, unindex_node(Ref(caller), 4));
    EXPECT_CALL(unindex_node, unindex_node(Ref(caller), 3));
    ASSERT_TRUE(sut.try_inline_syntax(caller, 4).has_value());
}

TEST_F(SyntaxInlinerTest, ARefusedInliningWarmsNothing) {
    // c(a, b) = g(a, a): a's argument is node 2, a call.
    set_callee(52, {{50, node{.content = node::param{.index = 0}}},
                    {51, node{.content = node::param{.index = 0}}},
                    {52, node{.content = node::call{.definition = named, .children = {50, 51}}}}});
    EXPECT_CALL(warm_neighbourhood, warm_neighbourhood(_, _)).Times(0);
    EXPECT_FALSE(sut.try_inline_syntax(caller, 4).has_value());
}
