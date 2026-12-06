#include <memory>
#include <optional>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/call_syntax_inliner.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockGetBody {
    MOCK_METHOD(body*, get, (const function_definition*), (const));
};
struct MockMakeNodeId {
    MOCK_METHOD(node_id, make_node_id, ());
};

// The caller is f(c(g(p0), p1), p1) over nodes: 1 = p0, 2 = g(1), 3 = p1, 4 = c(2, 3), 5 = p1, 6 = f(4, 5), where c
// is the callee. Each test builds the callee's body over nodes 50 and up. New IDs start at 100.
struct CallSyntaxInlinerTest : public ::testing::Test {
    NiceMock<MockGetBody> get_body;
    NiceMock<MockMakeNodeId> make_node_id;
    call_syntax_inliner<NiceMock<MockGetBody>, NiceMock<MockMakeNodeId>> sut{get_body, make_node_id};

    std::shared_ptr<const function_definition> named = make_definition("f");
    std::shared_ptr<const function_definition> callee = make_definition("c");
    body caller{{nullptr, nullptr}};
    body callee_body{{nullptr, nullptr}};
    node_id next_id = 100;

    std::shared_ptr<const function_definition> make_definition(const char* name) const {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .function_type = nullptr, .callable = {}});
    }
    void SetUp() override {
        caller.insert_node(1, node{.content = node::param{.index = 0}});
        caller.insert_node(2, node{.content = node::call{.definition = named, .children = {1}}});
        caller.insert_node(3, node{.content = node::param{.index = 1}});
        caller.insert_node(4, node{.content = node::call{.definition = callee, .children = {2, 3}}});
        caller.insert_node(5, node{.content = node::param{.index = 1}});
        caller.insert_node(6, node{.content = node::call{.definition = named, .children = {4, 5}}});
        caller.set_root(6);
        ON_CALL(get_body, get(_)).WillByDefault(Return(nullptr));
        ON_CALL(get_body, get(callee.get())).WillByDefault(Return(&callee_body));
        ON_CALL(make_node_id, make_node_id()).WillByDefault([this]() { return next_id++; });
    }
    const std::vector<node_id>& children(node_id id) const {
        return std::get<node::call>(caller.get_node(id).content).children;
    }
};

}

TEST_F(CallSyntaxInlinerTest, ACallToAPrimitiveIsRefusedAndNothingChanges) {
    EXPECT_FALSE(sut.try_inline_syntax(caller, 6).has_value());
    EXPECT_EQ(caller.get_nodes().size(), 6u);
}

TEST_F(CallSyntaxInlinerTest, CopiesOfTheCalleesNodesTakeTheCallsSlotOverTheArguments) {
    // c(a, b) = g(b, a)
    callee_body.insert_node(50, node{.content = node::param{.index = 1}});
    callee_body.insert_node(51, node{.content = node::param{.index = 0}});
    callee_body.insert_node(52, node{.content = node::call{.definition = named, .children = {50, 51}}});
    callee_body.set_root(52);
    const std::optional<inlined_call> inlined = sut.try_inline_syntax(caller, 4);
    ASSERT_TRUE(inlined.has_value());
    EXPECT_EQ(inlined.value().copied, (std::vector<std::pair<node_id, node_id>>{{52, 100}}));
    EXPECT_TRUE(inlined.value().duplicated.empty());
    EXPECT_TRUE(inlined.value().unread.empty());
    EXPECT_EQ(children(6), (std::vector<node_id>{100, 5}));
    EXPECT_EQ(children(100), (std::vector<node_id>{3, 2}));
    EXPECT_FALSE(caller.get_nodes().contains(4));
    EXPECT_EQ(caller.get_nodes().size(), 6u);
}

TEST_F(CallSyntaxInlinerTest, TheCalleeIsLeftAsItIs) {
    callee_body.insert_node(50, node{.content = node::param{.index = 1}});
    callee_body.insert_node(51, node{.content = node::param{.index = 0}});
    callee_body.insert_node(52, node{.content = node::call{.definition = named, .children = {50, 51}}});
    callee_body.set_root(52);
    ASSERT_TRUE(sut.try_inline_syntax(caller, 4).has_value());
    EXPECT_EQ(callee_body.get_nodes().size(), 3u);
    EXPECT_EQ(callee_body.get_root(), 52u);
}

TEST_F(CallSyntaxInlinerTest, ReferencesAndNestedCallsAreCopiedParentsFirst) {
    // c(a, b) = g(r, g(a, b))
    callee_body.insert_node(50, node{.content = node::reference{.definition = named}});
    callee_body.insert_node(51, node{.content = node::param{.index = 0}});
    callee_body.insert_node(52, node{.content = node::param{.index = 1}});
    callee_body.insert_node(53, node{.content = node::call{.definition = named, .children = {51, 52}}});
    callee_body.insert_node(54, node{.content = node::call{.definition = named, .children = {50, 53}}});
    callee_body.set_root(54);
    const std::optional<inlined_call> inlined = sut.try_inline_syntax(caller, 4);
    ASSERT_TRUE(inlined.has_value());
    EXPECT_EQ(inlined.value().copied, (std::vector<std::pair<node_id, node_id>>{{54, 100}, {50, 101}, {53, 102}}));
    EXPECT_EQ(children(100), (std::vector<node_id>{101, 102}));
    EXPECT_EQ(children(102), (std::vector<node_id>{2, 3}));
    EXPECT_EQ(caller.get_node(101), (node{.content = node::reference{.definition = named}}));
}

TEST_F(CallSyntaxInlinerTest, AnArgumentNoParamReadsIsErasedWholeParentsFirst) {
    // c(a, b) = g(b)
    callee_body.insert_node(50, node{.content = node::param{.index = 1}});
    callee_body.insert_node(51, node{.content = node::call{.definition = named, .children = {50}}});
    callee_body.set_root(51);
    const std::optional<inlined_call> inlined = sut.try_inline_syntax(caller, 4);
    ASSERT_TRUE(inlined.has_value());
    EXPECT_EQ(inlined.value().unread, (std::vector<node_id>{2, 1}));
    EXPECT_FALSE(caller.get_nodes().contains(1));
    EXPECT_FALSE(caller.get_nodes().contains(2));
    EXPECT_EQ(caller.get_nodes().size(), 4u);
}

TEST_F(CallSyntaxInlinerTest, ACalleeThatIsOnlyAParamInlinesToItsArgument) {
    // c(a, b) = a
    callee_body.insert_node(50, node{.content = node::param{.index = 0}});
    callee_body.set_root(50);
    const std::optional<inlined_call> inlined = sut.try_inline_syntax(caller, 4);
    ASSERT_TRUE(inlined.has_value());
    EXPECT_TRUE(inlined.value().copied.empty());
    EXPECT_EQ(inlined.value().unread, (std::vector<node_id>{3}));
    EXPECT_EQ(children(6), (std::vector<node_id>{2, 5}));
}

TEST_F(CallSyntaxInlinerTest, InliningAtTheRootMakesTheCopyTheRoot) {
    // The caller becomes c(f(...), p0) at node 9, with c(a, b) = g(a).
    callee_body.insert_node(50, node{.content = node::param{.index = 0}});
    callee_body.insert_node(51, node{.content = node::call{.definition = named, .children = {50}}});
    callee_body.set_root(51);
    caller.insert_node(8, node{.content = node::param{.index = 0}});
    caller.insert_node(9, node{.content = node::call{.definition = callee, .children = {6, 8}}});
    caller.set_root(9);
    ASSERT_TRUE(sut.try_inline_syntax(caller, 9).has_value());
    EXPECT_EQ(caller.get_root(), 100u);
    EXPECT_EQ(children(100), (std::vector<node_id>{6}));
    EXPECT_FALSE(caller.get_nodes().contains(8));
}

TEST_F(CallSyntaxInlinerTest, AParamReadTwiceGetsACopyOfAnArgumentThatIsAParam) {
    // c(a, b) = g(b, b): b's argument is node 3, a param.
    callee_body.insert_node(50, node{.content = node::param{.index = 1}});
    callee_body.insert_node(51, node{.content = node::param{.index = 1}});
    callee_body.insert_node(52, node{.content = node::call{.definition = named, .children = {50, 51}}});
    callee_body.set_root(52);
    const std::optional<inlined_call> inlined = sut.try_inline_syntax(caller, 4);
    ASSERT_TRUE(inlined.has_value());
    EXPECT_EQ(inlined.value().duplicated, (std::vector<std::pair<node_id, node_id>>{{3, 101}}));
    EXPECT_EQ(children(100), (std::vector<node_id>{101, 3}));
    EXPECT_EQ(caller.get_node(101), (node{.content = node::param{.index = 1}}));
}

TEST_F(CallSyntaxInlinerTest, AParamReadTwiceWhoseArgumentIsAComputationIsRefusedAndNothingChanges) {
    // c(a, b) = g(a, a): a's argument is node 2, a call.
    callee_body.insert_node(50, node{.content = node::param{.index = 0}});
    callee_body.insert_node(51, node{.content = node::param{.index = 0}});
    callee_body.insert_node(52, node{.content = node::call{.definition = named, .children = {50, 51}}});
    callee_body.set_root(52);
    EXPECT_CALL(make_node_id, make_node_id()).Times(0);
    EXPECT_FALSE(sut.try_inline_syntax(caller, 4).has_value());
    EXPECT_EQ(caller.get_nodes().size(), 6u);
    EXPECT_EQ(children(6), (std::vector<node_id>{4, 5}));
}
