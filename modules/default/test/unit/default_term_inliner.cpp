#include <memory>
#include <string>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/default_term_inliner.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using definition_t = std::shared_ptr<const function_definition>;

struct MockReadTerm {
    MOCK_METHOD(term, read_term, (const expression&), (const));
};

// A body read as g(x1, h(x0)), inlined on the arguments p5 and p7.
struct DefaultTermInlinerTest : public ::testing::Test {
    NiceMock<MockReadTerm> read_term;
    default_term_inliner<NiceMock<MockReadTerm>> sut{read_term};
    definition_t g = make_definition("g", nullptr);
    definition_t h = make_definition("h", nullptr);
    definition_t body = make_definition("body", std::make_shared<expression>(
                                                     expression{.parameter_types = {}, .root = 0, .nodes = {}}));
    std::vector<term> arguments{param(5), param(7)};

    static definition_t make_definition(std::string name, std::shared_ptr<expression> syntax) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = std::move(syntax)});
    }
    static term param(size_t index) { return term{.content = term::param{.index = index}}; }
    static size_t index_of(const term& read) { return std::get<term::param>(read.content).index; }
};

}

TEST_F(DefaultTermInlinerTest, APrimitiveIsCalledOnTheArguments) {
    const term made = sut.inline_call(g, arguments);
    const term::call& call = std::get<term::call>(made.content);
    EXPECT_EQ(call.definition, g);
    EXPECT_EQ(index_of(call.children[0]), 5u);
    EXPECT_EQ(index_of(call.children[1]), 7u);
}

TEST_F(DefaultTermInlinerTest, ABodyGivesItsTermWithEveryParamReplacedByItsArgument) {
    EXPECT_CALL(read_term, read_term(_))
        .WillOnce(Return(term{.content = term::call{
                                  .definition = g,
                                  .children = {param(1), term{.content = term::call{.definition = h,
                                                                                    .children = {param(0)}}}}}}));
    const term made = sut.inline_call(body, arguments);
    const term::call& call = std::get<term::call>(made.content);
    EXPECT_EQ(call.definition, g);
    EXPECT_EQ(index_of(call.children[0]), 7u);
    const term::call& inner = std::get<term::call>(call.children[1].content);
    EXPECT_EQ(inner.definition, h);
    EXPECT_EQ(index_of(inner.children[0]), 5u);
}

TEST_F(DefaultTermInlinerTest, AReferenceInTheBodyIsKept) {
    EXPECT_CALL(read_term, read_term(_)).WillOnce(Return(term{.content = term::reference{.definition = h}}));
    EXPECT_EQ(std::get<term::reference>(sut.inline_call(body, arguments).content).definition, h);
}
