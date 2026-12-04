#include <stdexcept>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/node_substituter.hpp"

using ::testing::_;
using ::testing::Return;

namespace {

struct MockInternNode {
    MOCK_METHOD(const node*, intern, (node));
};

struct NodeSubstituterTest : public ::testing::Test {
    MockInternNode intern_node;
    node_substituter<MockInternNode> sut{intern_node};

    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    function_definition four{
        .name = "4",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    node p0{.content = node::param{.index = 0}};
    node p1{.content = node::param{.index = 1}};
    node host_a{.content = node::param{.index = 5}};
    node host_b{.content = node::param{.index = 6}};
    node rebuilt{.content = node::param{.index = 99}};
};

}

TEST_F(NodeSubstituterTest, AParamBecomesTheReplacementAtItsIndex) {
    EXPECT_CALL(intern_node, intern(_)).Times(0);
    EXPECT_EQ(sut.substitute(&p1, {&host_a, &host_b}), &host_b);
}

TEST_F(NodeSubstituterTest, ACallIsRebuiltOverItsSubstitutedChildren) {
    const node sum{.content = node::call{.definition = &add, .children = {&p1, &p0}}};
    const node expected{.content = node::call{.definition = &add, .children = {&host_b, &host_a}}};
    EXPECT_CALL(intern_node, intern(expected)).WillOnce(Return(&rebuilt));
    EXPECT_EQ(sut.substitute(&sum, {&host_a, &host_b}), &rebuilt);
}

TEST_F(NodeSubstituterTest, ANullaryCallIsRebuiltUnchanged) {
    const node literal{.content = node::call{.definition = &four, .children = {}}};
    EXPECT_CALL(intern_node, intern(literal)).WillOnce(Return(&rebuilt));
    EXPECT_EQ(sut.substitute(&literal, {}), &rebuilt);
}

TEST_F(NodeSubstituterTest, ASharedSubtermIsRebuiltOnce) {
    const node literal{.content = node::call{.definition = &four, .children = {}}};
    const node sum{.content = node::call{.definition = &add, .children = {&literal, &literal}}};
    const node expected_sum{.content = node::call{.definition = &add, .children = {&rebuilt, &rebuilt}}};
    node final_sum{.content = node::param{.index = 100}};
    EXPECT_CALL(intern_node, intern(literal)).Times(1).WillOnce(Return(&rebuilt));
    EXPECT_CALL(intern_node, intern(expected_sum)).WillOnce(Return(&final_sum));
    EXPECT_EQ(sut.substitute(&sum, {}), &final_sum);
}

TEST_F(NodeSubstituterTest, AParamWithNoReplacementThrowsInDebug) {
    EXPECT_THROW(sut.substitute(&p1, {&host_a}), std::logic_error);
}
