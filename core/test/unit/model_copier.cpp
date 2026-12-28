#include <memory>
#include <string>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/model_copier.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition,
                (std::string, std::shared_ptr<expression>));
};

// The model calls the helper `h` twice and the primitive `p` once; `h` calls `p`. The mocked maker makes a definition
// of the name and the expression it is handed.
struct ModelCopierTest : public ::testing::Test {
    static std::shared_ptr<const function_definition> define(std::string name, std::shared_ptr<expression> e) {
        return std::make_shared<const function_definition>(
            function_definition{.name = std::move(name), .parameter_count = 1, .callable = {}, .expression = e});
    }
    NiceMock<MockMakeDefinition> make_definition;
    model_copier<NiceMock<MockMakeDefinition>> sut{make_definition};
    std::shared_ptr<const function_definition> primitive = define("p", nullptr);
    std::shared_ptr<const function_definition> helper = define(
        "h", std::make_shared<expression>(expression{
                 .parameter_count = 1,
                 .roots = {2},
                 .nodes = {{1, node{.content = node::param{.index = 0}}},
                           {2, node{.content = node::call{.definition = primitive, .children = {1}}}}}}));
    std::shared_ptr<expression> body = std::make_shared<expression>(expression{
        .parameter_count = 1,
        .roots = {6},
        .nodes = {{3, node{.content = node::param{.index = 0}}},
                  {4, node{.content = node::call{.definition = helper, .children = {3}}}},
                  {5, node{.content = node::call{.definition = helper, .children = {4}}}},
                  {6, node{.content = node::call{.definition = primitive, .children = {5}}}}}});
    std::shared_ptr<const function_definition> model = define("model", body);

    void SetUp() override {
        ON_CALL(make_definition, make_definition(_, _)).WillByDefault(&ModelCopierTest::define);
    }
    static const std::shared_ptr<const function_definition>& callee(const expression& e, node_id id) {
        return std::get<node::call>(e.nodes.at(id).content).definition;
    }
};

}

TEST_F(ModelCopierTest, TheCopyHasItsOwnExpressionsAndSharesThePrimitives) {
    const std::shared_ptr<const function_definition> copied = sut.copy_model(*model);
    EXPECT_EQ(copied->name, "model");
    EXPECT_NE(copied->expression, body);
    const std::shared_ptr<const function_definition>& helper_copy = callee(*copied->expression, 4);
    EXPECT_NE(helper_copy, helper);
    EXPECT_EQ(helper_copy->name, "h");
    EXPECT_NE(helper_copy->expression, helper->expression);
    EXPECT_EQ(callee(*copied->expression, 6), primitive);
    EXPECT_EQ(callee(*helper_copy->expression, 2), primitive);
}

TEST_F(ModelCopierTest, AHelperCalledTwiceIsCopiedOnce) {
    const std::shared_ptr<const function_definition> copied = sut.copy_model(*model);
    EXPECT_EQ(callee(*copied->expression, 4), callee(*copied->expression, 5));
}

TEST_F(ModelCopierTest, ChangingTheModelLeavesTheCopy) {
    const std::shared_ptr<const function_definition> copied = sut.copy_model(*model);
    const expression kept = *callee(*copied->expression, 4)->expression;
    helper->expression->nodes.at(2) = node{.content = node::param{.index = 0}};
    body->roots = {3};
    EXPECT_EQ(copied->expression->roots, (std::vector<node_id>{6}));
    EXPECT_EQ(*callee(*copied->expression, 4)->expression, kept);
}
