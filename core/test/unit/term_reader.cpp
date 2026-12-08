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
    std::shared_ptr<const function_definition> add = make_named("add");
    std::shared_ptr<const function_definition> inc = make_named("inc");
    static std::shared_ptr<const function_definition> make_named(std::string name) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
};

}

TEST_F(TermReaderTest, AParamIsReadWithItsIndex) {
    const expression read{.parameter_types = {}, .root = 7, .nodes = {{7, node{.content = node::param{.index = 2}}}}};
    EXPECT_EQ(std::get<term::param>(sut.read_term(read).content).index, 2u);
}

TEST_F(TermReaderTest, AReferenceIsReadWithItsDefinition) {
    const expression read{.parameter_types = {},
                          .root = 3,
                          .nodes = {{3, node{.content = node::reference{.definition = inc}}}}};
    EXPECT_EQ(std::get<term::reference>(sut.read_term(read).content).definition, inc);
}

TEST_F(TermReaderTest, ACallIsReadWithItsChildrenInOrder) {
    // add(inc(x1), x0), its nodes numbered out of order.
    const expression read{.parameter_types = {},
                          .root = 5,
                          .nodes = {{1, node{.content = node::param{.index = 0}}},
                                    {2, node{.content = node::param{.index = 1}}},
                                    {4, node{.content = node::call{.definition = inc, .children = {2}}}},
                                    {5, node{.content = node::call{.definition = add, .children = {4, 1}}}}}};
    const term read_term = sut.read_term(read);
    const term::call& outer = std::get<term::call>(read_term.content);
    EXPECT_EQ(outer.definition, add);
    ASSERT_EQ(outer.children.size(), 2u);
    const term::call& inner = std::get<term::call>(outer.children[0].content);
    EXPECT_EQ(inner.definition, inc);
    ASSERT_EQ(inner.children.size(), 1u);
    EXPECT_EQ(std::get<term::param>(inner.children[0].content).index, 1u);
    EXPECT_EQ(std::get<term::param>(outer.children[1].content).index, 0u);
}

TEST_F(TermReaderTest, OnlyTheTreeUnderTheRootIsRead) {
    const expression read{.parameter_types = {},
                          .root = 2,
                          .nodes = {{1, node{.content = node::call{.definition = add, .children = {}}}},
                                    {2, node{.content = node::call{.definition = inc, .children = {}}}}}};
    const term built = sut.read_term(read);
    const term::call& call = std::get<term::call>(built.content);
    EXPECT_EQ(call.definition, inc);
    EXPECT_TRUE(call.children.empty());
}
