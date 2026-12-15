#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <gtest/gtest.h>
#include "infrastructure/subtree_reader.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"

namespace {

struct SubtreeReaderTest : public ::testing::Test {
    subtree_reader sut;
    std::shared_ptr<const function_definition> and_definition = make_named("and", 2);
    std::shared_ptr<const function_definition> not_definition = make_named("not", 1);
    std::shared_ptr<const function_definition> true_definition = make_named("true", 0);

    // and(not(x1), x0) at 5, beside not(true) at 7; nodes numbered out of order.
    expression read{.parameter_count = 2,
                    .roots = {5, 7},
                    .nodes = {{1, node{.content = node::param{.index = 0}}},
                              {2, node{.content = node::param{.index = 1}}},
                              {4, node{.content = node::call{.definition = not_definition, .children = {2}}}},
                              {5, node{.content = node::call{.definition = and_definition, .children = {4, 1}}}},
                              {6, node{.content = node::call{.definition = true_definition, .children = {}}}},
                              {7, node{.content = node::call{.definition = not_definition, .children = {6}}}}}};

    static std::shared_ptr<const function_definition> make_named(std::string name, size_t parameter_count) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .parameter_count = parameter_count, .callable = {}, .expression = nullptr});
    }
};

}

TEST_F(SubtreeReaderTest, AParamIsReadWithItsIndex) {
    const term read_term = sut.read_subtree(read, 2);
    EXPECT_EQ(std::get<term::param>(read_term.content).index, 1u);
}

TEST_F(SubtreeReaderTest, ANullaryCallIsReadWithNoChildren) {
    const term read_term = sut.read_subtree(read, 6);
    const term::call& call = std::get<term::call>(read_term.content);
    EXPECT_EQ(call.definition, true_definition);
    EXPECT_TRUE(call.children.empty());
}

TEST_F(SubtreeReaderTest, NestedCallsAreReadWithTheirChildrenInOrder) {
    const term read_term = sut.read_subtree(read, 5);
    const term::call& outer = std::get<term::call>(read_term.content);
    EXPECT_EQ(outer.definition, and_definition);
    ASSERT_EQ(outer.children.size(), 2u);
    const term::call& inner = std::get<term::call>(outer.children[0].content);
    EXPECT_EQ(inner.definition, not_definition);
    ASSERT_EQ(inner.children.size(), 1u);
    EXPECT_EQ(std::get<term::param>(inner.children[0].content).index, 1u);
    EXPECT_EQ(std::get<term::param>(outer.children[1].content).index, 0u);
}

TEST_F(SubtreeReaderTest, OnlyTheSubtreeUnderTheNodeIsRead) {
    const term read_term = sut.read_subtree(read, 4);
    const term::call& call = std::get<term::call>(read_term.content);
    EXPECT_EQ(call.definition, not_definition);
    ASSERT_EQ(call.children.size(), 1u);
    EXPECT_EQ(std::get<term::param>(call.children[0].content).index, 1u);
}

TEST_F(SubtreeReaderTest, ASubtreeThatIsNotARootIsReadAsWellAsARoot) {
    const term read_term = sut.read_subtree(read, 7);
    const term::call& call = std::get<term::call>(read_term.content);
    EXPECT_EQ(call.definition, not_definition);
    ASSERT_EQ(call.children.size(), 1u);
    EXPECT_EQ(std::get<term::call>(call.children[0].content).definition, true_definition);
}
