#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <gtest/gtest.h>
#include "infrastructure/term_reader.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"

namespace {

struct TermReaderTest : public ::testing::Test {
    term_reader sut;
    std::shared_ptr<const function_definition> and_definition = make_named("and", 2);
    std::shared_ptr<const function_definition> not_definition = make_named("not", 1);
    static std::shared_ptr<const function_definition> make_named(std::string name, size_t parameter_count) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .parameter_count = parameter_count, .callable = {}, .expression = nullptr});
    }
};

}

TEST_F(TermReaderTest, AParamIsReadWithItsIndex) {
    const expression read{.parameter_count = 3, .roots = {7}, .nodes = {{7, node{.content = node::param{.index = 2}}}}};
    const std::vector<term> terms = sut.read_terms(read);
    ASSERT_EQ(terms.size(), 1u);
    EXPECT_EQ(std::get<term::param>(terms[0].content).index, 2u);
}

TEST_F(TermReaderTest, ACallIsReadWithItsChildrenInOrder) {
    // and(not(x1), x0), its nodes numbered out of order.
    const expression read{.parameter_count = 2,
                          .roots = {5},
                          .nodes = {{1, node{.content = node::param{.index = 0}}},
                                    {2, node{.content = node::param{.index = 1}}},
                                    {4, node{.content = node::call{.definition = not_definition, .children = {2}}}},
                                    {5, node{.content = node::call{.definition = and_definition, .children = {4, 1}}}}}};
    const std::vector<term> terms = sut.read_terms(read);
    ASSERT_EQ(terms.size(), 1u);
    const term::call& outer = std::get<term::call>(terms[0].content);
    EXPECT_EQ(outer.definition, and_definition);
    ASSERT_EQ(outer.children.size(), 2u);
    const term::call& inner = std::get<term::call>(outer.children[0].content);
    EXPECT_EQ(inner.definition, not_definition);
    ASSERT_EQ(inner.children.size(), 1u);
    EXPECT_EQ(std::get<term::param>(inner.children[0].content).index, 1u);
    EXPECT_EQ(std::get<term::param>(outer.children[1].content).index, 0u);
}

TEST_F(TermReaderTest, OnlyTheTreeUnderTheRootIsRead) {
    const expression read{.parameter_count = 0,
                          .roots = {2},
                          .nodes = {{1, node{.content = node::call{.definition = and_definition, .children = {}}}},
                                    {2, node{.content = node::call{.definition = not_definition, .children = {}}}}}};
    const std::vector<term> terms = sut.read_terms(read);
    ASSERT_EQ(terms.size(), 1u);
    const term::call& call = std::get<term::call>(terms[0].content);
    EXPECT_EQ(call.definition, not_definition);
    EXPECT_TRUE(call.children.empty());
}

TEST_F(TermReaderTest, TwoRootsAreReadAsTwoTermsInOrder) {
    // y0 = not(x1), y1 = x0, the second root numbered first.
    const expression read{.parameter_count = 2,
                          .roots = {3, 1},
                          .nodes = {{1, node{.content = node::param{.index = 0}}},
                                    {2, node{.content = node::param{.index = 1}}},
                                    {3, node{.content = node::call{.definition = not_definition, .children = {2}}}}}};
    const std::vector<term> terms = sut.read_terms(read);
    ASSERT_EQ(terms.size(), 2u);
    const term::call& first = std::get<term::call>(terms[0].content);
    EXPECT_EQ(first.definition, not_definition);
    ASSERT_EQ(first.children.size(), 1u);
    EXPECT_EQ(std::get<term::param>(first.children[0].content).index, 1u);
    EXPECT_EQ(std::get<term::param>(terms[1].content).index, 0u);
}

TEST_F(TermReaderTest, AnExpressionWithNoRootsIsReadAsNoTerms) {
    const expression read{.parameter_count = 1, .roots = {}, .nodes = {{1, node{.content = node::param{.index = 0}}}}};
    EXPECT_TRUE(sut.read_terms(read).empty());
}
