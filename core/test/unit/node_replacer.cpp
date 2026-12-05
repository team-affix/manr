#include <stdexcept>
#include <gmock/gmock.h>
#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/node_position_pool.hpp"
#include "infrastructure/node_replacer.hpp"

using ::testing::_;
using ::testing::InSequence;
using ::testing::Return;

namespace {

struct MockInternNode {
    MOCK_METHOD(const node*, intern, (node));
};

struct NodeReplacerTest : public ::testing::Test {
    node_position_pool positions;
    std::shared_ptr<const node_position> at(const std::vector<size_t>& steps) {
        std::shared_ptr<const node_position> built = nullptr;
        for (const size_t index : steps)
            built = positions.make_node_position(built, index);
        return built;
    }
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
    node rebuilt{.content = node::param{.index = 98}};
    node rebuilt_outer{.content = node::param{.index = 99}};
};

}

TEST_F(NodeReplacerTest, TheEmptyPositionReplacesTheWholeTree) {
    const node sum{.content = node::call{.definition = &add, .children = {&x, &y}}};
    EXPECT_CALL(intern_node, intern(_)).Times(0);
    EXPECT_EQ(sut.replace(&sum, at({}), &replacement), &replacement);
}

TEST_F(NodeReplacerTest, TheCallAboveThePositionIsRebuilt) {
    const node sum{.content = node::call{.definition = &add, .children = {&x, &y}}};
    const node expected{.content = node::call{.definition = &add, .children = {&x, &replacement}}};
    EXPECT_CALL(intern_node, intern(expected)).WillOnce(Return(&rebuilt));
    EXPECT_EQ(sut.replace(&sum, at({1}), &replacement), &rebuilt);
}

TEST_F(NodeReplacerTest, OnlyTheOccurrenceAtThePositionIsReplaced) {
    const node twice{.content = node::call{.definition = &add, .children = {&x, &x}}};
    const node expected{.content = node::call{.definition = &add, .children = {&replacement, &x}}};
    EXPECT_CALL(intern_node, intern(expected)).WillOnce(Return(&rebuilt));
    EXPECT_EQ(sut.replace(&twice, at({0}), &replacement), &rebuilt);
}

TEST_F(NodeReplacerTest, OnlyThePathIsRebuiltInnermostFirst) {
    const node inner{.content = node::call{.definition = &add, .children = {&x, &y}}};
    const node outer{.content = node::call{.definition = &add, .children = {&inner, &inner}}};
    const node expected_inner{.content = node::call{.definition = &add, .children = {&replacement, &y}}};
    const node expected_outer{.content = node::call{.definition = &add, .children = {&inner, &rebuilt}}};
    InSequence in_order;
    EXPECT_CALL(intern_node, intern(expected_inner)).WillOnce(Return(&rebuilt));
    EXPECT_CALL(intern_node, intern(expected_outer)).WillOnce(Return(&rebuilt_outer));
    EXPECT_EQ(sut.replace(&outer, at({1, 0}), &replacement), &rebuilt_outer);
}

TEST_F(NodeReplacerTest, APositionBelowAParamThrowsInDebug) {
    EXPECT_THROW(sut.replace(&x, at({0}), &replacement), std::logic_error);
}
