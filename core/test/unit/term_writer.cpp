#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/term_writer.hpp"

namespace {

using ::testing::NiceMock;
using ::testing::Return;

struct MockMakeId {
    MOCK_METHOD(node_id, make_id, ());
};

// IDs are handed out 10, 11, 12, ... in order.
struct TermWriterTest : public ::testing::Test {
    NiceMock<MockMakeId> make_id;
    term_writer<NiceMock<MockMakeId>> sut{make_id};

    std::shared_ptr<const function_definition> and_definition = make_definition("and", 2);
    std::shared_ptr<const function_definition> not_definition = make_definition("not", 1);
    node_id next_id = 10;

    void SetUp() override {
        ON_CALL(make_id, make_id()).WillByDefault([this]() { return next_id++; });
    }
    static std::shared_ptr<const function_definition> make_definition(const char* name, size_t parameter_count) {
        return std::make_shared<const function_definition>(function_definition{
            .name = name, .parameter_count = parameter_count, .callable = {}, .expression = nullptr});
    }
    static term make_param(size_t index) {
        return term{.content = term::param{.index = index}};
    }
};

}

TEST_F(TermWriterTest, TheExpressionKeepsTheGivenParameterCount) {
    const std::shared_ptr<expression> written = sut.write_terms(2, {make_param(1)});
    EXPECT_EQ(written->parameter_count, 2u);
}

TEST_F(TermWriterTest, AParamTermIsWrittenAsOneParamNodeAtTheRoot) {
    const std::shared_ptr<expression> written = sut.write_terms(2, {make_param(1)});
    EXPECT_EQ(written->roots, (std::vector<node_id>{10}));
    EXPECT_EQ(written->nodes, (std::map<node_id, node>{{10, node{.content = node::param{.index = 1}}}}));
}

TEST_F(TermWriterTest, ANullaryCallIsWrittenAsACallWithNoChildren) {
    const std::shared_ptr<expression> written =
        sut.write_terms(0, {term{.content = term::call{.definition = and_definition, .children = {}}}});
    EXPECT_EQ(written->nodes, (std::map<node_id, node>{
                                  {10, node{.content = node::call{.definition = and_definition, .children = {}}}}}));
}

TEST_F(TermWriterTest, ACallIsGivenItsIdBeforeItsChildrenLeftToRight) {
    term nested{.content = term::call{.definition = not_definition, .children = {make_param(0)}}};
    term anded{.content = term::call{.definition = and_definition, .children = {nested, make_param(1)}}};
    const std::shared_ptr<expression> written = sut.write_terms(2, {anded});
    EXPECT_EQ(written->roots, (std::vector<node_id>{10}));
    EXPECT_EQ(written->nodes,
              (std::map<node_id, node>{
                  {10, node{.content = node::call{.definition = and_definition, .children = {11, 13}}}},
                  {11, node{.content = node::call{.definition = not_definition, .children = {12}}}},
                  {12, node{.content = node::param{.index = 0}}},
                  {13, node{.content = node::param{.index = 1}}},
              }));
}

TEST_F(TermWriterTest, TwoTermsAreWrittenAsTwoRootsInOrder) {
    term negated{.content = term::call{.definition = not_definition, .children = {make_param(1)}}};
    const std::shared_ptr<expression> written = sut.write_terms(2, {make_param(0), negated});
    EXPECT_EQ(written->roots, (std::vector<node_id>{10, 11}));
    EXPECT_EQ(written->nodes,
              (std::map<node_id, node>{
                  {10, node{.content = node::param{.index = 0}}},
                  {11, node{.content = node::call{.definition = not_definition, .children = {12}}}},
                  {12, node{.content = node::param{.index = 1}}},
              }));
}

TEST_F(TermWriterTest, NoTermsAreWrittenAsNoRoots) {
    const std::shared_ptr<expression> written = sut.write_terms(1, {});
    EXPECT_TRUE(written->roots.empty());
    EXPECT_TRUE(written->nodes.empty());
}

TEST_F(TermWriterTest, EveryNodeGetsANewId) {
    EXPECT_CALL(make_id, make_id()).Times(3).WillRepeatedly([this]() { return next_id++; });
    sut.write_terms(
        1, {term{.content = term::call{.definition = and_definition, .children = {make_param(0), make_param(0)}}}});
}

TEST_F(TermWriterTest, EachWriteMakesANewExpression) {
    EXPECT_NE(sut.write_terms(1, {make_param(0)}), sut.write_terms(1, {make_param(0)}));
}
