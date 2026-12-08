#include <memory>
#include <typeindex>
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

    type int_type{.content = std::type_index(typeid(int))};
    std::shared_ptr<const function_definition> add = make_definition("add");
    std::shared_ptr<const function_definition> negate = make_definition("negate");
    node_id next_id = 10;

    void SetUp() override {
        ON_CALL(make_id, make_id()).WillByDefault([this]() { return next_id++; });
    }
    static std::shared_ptr<const function_definition> make_definition(const char* name) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
    static term make_param(size_t index) {
        return term{.content = term::param{.index = index}};
    }
};

}

TEST_F(TermWriterTest, TheExpressionKeepsTheGivenParameterTypes) {
    const std::shared_ptr<expression> written = sut.write_term({&int_type, &int_type}, make_param(1));
    EXPECT_EQ(written->parameter_types, (std::vector<const type*>{&int_type, &int_type}));
}

TEST_F(TermWriterTest, AParamTermIsWrittenAsOneParamNodeAtTheRoot) {
    const std::shared_ptr<expression> written = sut.write_term({&int_type, &int_type}, make_param(1));
    EXPECT_EQ(written->root, 10u);
    EXPECT_EQ(written->nodes, (std::map<node_id, node>{{10, node{.content = node::param{.index = 1}}}}));
}

TEST_F(TermWriterTest, AReferenceTermIsWrittenAsOneReferenceNode) {
    const std::shared_ptr<expression> written =
        sut.write_term({}, term{.content = term::reference{.definition = add}});
    EXPECT_EQ(written->root, 10u);
    EXPECT_EQ(written->nodes, (std::map<node_id, node>{{10, node{.content = node::reference{.definition = add}}}}));
}

TEST_F(TermWriterTest, ANullaryCallIsWrittenAsACallWithNoChildren) {
    const std::shared_ptr<expression> written =
        sut.write_term({}, term{.content = term::call{.definition = add, .children = {}}});
    EXPECT_EQ(written->nodes,
              (std::map<node_id, node>{{10, node{.content = node::call{.definition = add, .children = {}}}}}));
}

TEST_F(TermWriterTest, ACallIsGivenItsIdBeforeItsChildrenLeftToRight) {
    term nested{.content = term::call{.definition = negate, .children = {make_param(0)}}};
    term added{.content = term::call{.definition = add, .children = {nested, make_param(1)}}};
    const std::shared_ptr<expression> written = sut.write_term({&int_type, &int_type}, added);
    EXPECT_EQ(written->root, 10u);
    EXPECT_EQ(written->nodes,
              (std::map<node_id, node>{
                  {10, node{.content = node::call{.definition = add, .children = {11, 13}}}},
                  {11, node{.content = node::call{.definition = negate, .children = {12}}}},
                  {12, node{.content = node::param{.index = 0}}},
                  {13, node{.content = node::param{.index = 1}}},
              }));
}

TEST_F(TermWriterTest, EveryNodeGetsANewId) {
    EXPECT_CALL(make_id, make_id()).Times(3).WillRepeatedly([this]() { return next_id++; });
    sut.write_term({&int_type}, term{.content = term::call{.definition = add, .children = {make_param(0), make_param(0)}}});
}

TEST_F(TermWriterTest, EachWriteMakesANewExpression) {
    EXPECT_NE(sut.write_term({}, make_param(0)), sut.write_term({}, make_param(0)));
}
