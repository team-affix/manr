#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/node_replacer.hpp"

using ::testing::_;
using ::testing::Return;

namespace {

struct MockInternNode {
    MOCK_METHOD(const node*, intern, (node));
};

struct NodeReplacerTest : public ::testing::Test {
    MockInternNode intern_node;
    node_replacer<MockInternNode> sut{intern_node};

    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    node x{.content = node::param{.index = 0}};
    node y{.content = node::param{.index = 1}};
    node replacement{.content = node::param{.index = 7}};
    node rebuilt{.content = node::param{.index = 99}};
};

}

TEST_F(NodeReplacerTest, TheTargetItselfBecomesTheReplacement) {
    EXPECT_CALL(intern_node, intern(_)).Times(0);
    EXPECT_EQ(sut.replace(&x, &x, &replacement), &replacement);
}

TEST_F(NodeReplacerTest, ATreeWithoutTheTargetIsReturnedAsItIs) {
    const node sum{.content = node::call{.definition = &add, .children = {&x, &y}}};
    EXPECT_CALL(intern_node, intern(_)).Times(0);
    EXPECT_EQ(sut.replace(&sum, &replacement, &rebuilt), &sum);
}

TEST_F(NodeReplacerTest, TheCallAboveTheTargetIsRebuilt) {
    const node sum{.content = node::call{.definition = &add, .children = {&x, &y}}};
    const node expected{.content = node::call{.definition = &add, .children = {&x, &replacement}}};
    EXPECT_CALL(intern_node, intern(expected)).WillOnce(Return(&rebuilt));
    EXPECT_EQ(sut.replace(&sum, &y, &replacement), &rebuilt);
}

TEST_F(NodeReplacerTest, EveryOccurrenceOfTheTargetIsReplaced) {
    const node twice{.content = node::call{.definition = &add, .children = {&y, &y}}};
    const node expected{.content = node::call{.definition = &add, .children = {&replacement, &replacement}}};
    EXPECT_CALL(intern_node, intern(expected)).WillOnce(Return(&rebuilt));
    EXPECT_EQ(sut.replace(&twice, &y, &replacement), &rebuilt);
}

TEST_F(NodeReplacerTest, ASharedParentIsRebuiltOnce) {
    const node inner{.content = node::call{.definition = &add, .children = {&x, &y}}};
    const node outer{.content = node::call{.definition = &add, .children = {&inner, &inner}}};
    const node expected_inner{.content = node::call{.definition = &add, .children = {&replacement, &y}}};
    const node expected_outer{.content = node::call{.definition = &add, .children = {&rebuilt, &rebuilt}}};
    node final_outer{.content = node::param{.index = 100}};
    EXPECT_CALL(intern_node, intern(expected_inner)).Times(1).WillOnce(Return(&rebuilt));
    EXPECT_CALL(intern_node, intern(expected_outer)).WillOnce(Return(&final_outer));
    EXPECT_EQ(sut.replace(&outer, &x, &replacement), &final_outer);
}
