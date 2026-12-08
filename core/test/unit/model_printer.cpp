#include <memory>
#include <gtest/gtest.h>
#include "infrastructure/model_printer.hpp"

namespace {

// Primitives `add` and `zero`; helpers are made per test. Node IDs are unique across expressions.
struct ModelPrinterTest : public ::testing::Test {
    model_printer sut;

    std::shared_ptr<const function_definition> add = make_definition("add", nullptr);
    std::shared_ptr<const function_definition> zero = make_definition("zero", nullptr);

    static std::shared_ptr<const function_definition> make_definition(const char* name,
                                                                      std::shared_ptr<expression> defined) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .function_type = nullptr, .callable = {}, .expression = defined});
    }
    static node make_call(std::shared_ptr<const function_definition> called, std::vector<node_id> children) {
        return node{.content = node::call{.definition = std::move(called), .children = std::move(children)}};
    }
    static node make_param(size_t index) {
        return node{.content = node::param{.index = index}};
    }
};

}

TEST_F(ModelPrinterTest, AModelPrintsAsItsNameItsParamsAndItsBody) {
    const std::shared_ptr<const function_definition> model = make_definition(
        "model", std::make_shared<expression>(expression{
                     .parameter_types = {nullptr, nullptr},
                     .root = 1,
                     .nodes = {{1, make_call(add, {2, 3})}, {2, make_param(0)}, {3, make_param(1)}}}));
    EXPECT_EQ(sut.print_model(*model), "model(x0, x1) = add(x0, x1)\n");
}

TEST_F(ModelPrinterTest, AModelWithNoParamsPrintsEmptyParentheses) {
    const std::shared_ptr<const function_definition> model = make_definition(
        "model", std::make_shared<expression>(
                     expression{.parameter_types = {}, .root = 1, .nodes = {{1, make_call(zero, {})}}}));
    EXPECT_EQ(sut.print_model(*model), "model() = zero\n");
}

TEST_F(ModelPrinterTest, ANullaryCallPrintsAsTheDefinitionsName) {
    const std::shared_ptr<const function_definition> model = make_definition(
        "model", std::make_shared<expression>(expression{
                     .parameter_types = {nullptr},
                     .root = 1,
                     .nodes = {{1, make_call(add, {2, 3})}, {2, make_call(zero, {})}, {3, make_param(0)}}}));
    EXPECT_EQ(sut.print_model(*model), "model(x0) = add(zero, x0)\n");
}

TEST_F(ModelPrinterTest, AReferencePrintsAsTheDefinitionsName) {
    const std::shared_ptr<const function_definition> model = make_definition(
        "model", std::make_shared<expression>(expression{
                     .parameter_types = {nullptr},
                     .root = 1,
                     .nodes = {{1, make_call(add, {2, 3})},
                               {2, node{.content = node::reference{.definition = add}}},
                               {3, make_param(0)}}}));
    EXPECT_EQ(sut.print_model(*model), "model(x0) = add(add, x0)\n");
}

TEST_F(ModelPrinterTest, NestedCallsPrintNested) {
    const std::shared_ptr<const function_definition> model = make_definition(
        "model", std::make_shared<expression>(expression{
                     .parameter_types = {nullptr},
                     .root = 1,
                     .nodes = {{1, make_call(add, {2, 3})},
                               {2, make_call(add, {4, 5})},
                               {3, make_param(0)},
                               {4, make_param(0)},
                               {5, make_call(zero, {})}}}));
    EXPECT_EQ(sut.print_model(*model), "model(x0) = add(add(x0, zero), x0)\n");
}

TEST_F(ModelPrinterTest, ACalledHelperIsPrintedOnItsOwnLineAfterTheModel) {
    const std::shared_ptr<const function_definition> helper = make_definition(
        "f1", std::make_shared<expression>(expression{
                  .parameter_types = {nullptr}, .root = 10, .nodes = {{10, make_call(add, {11, 12})},
                                                                      {11, make_param(0)},
                                                                      {12, make_param(0)}}}));
    const std::shared_ptr<const function_definition> model = make_definition(
        "model", std::make_shared<expression>(expression{
                     .parameter_types = {nullptr}, .root = 1, .nodes = {{1, make_call(helper, {2})}, {2, make_param(0)}}}));
    EXPECT_EQ(sut.print_model(*model), "model(x0) = f1(x0)\nf1(x0) = add(x0, x0)\n");
}

TEST_F(ModelPrinterTest, AReferencedHelperIsPrintedToo) {
    const std::shared_ptr<const function_definition> helper = make_definition(
        "f1", std::make_shared<expression>(
                  expression{.parameter_types = {}, .root = 10, .nodes = {{10, make_call(zero, {})}}}));
    const std::shared_ptr<const function_definition> model = make_definition(
        "model", std::make_shared<expression>(expression{
                     .parameter_types = {},
                     .root = 1,
                     .nodes = {{1, node{.content = node::reference{.definition = helper}}}}}));
    EXPECT_EQ(sut.print_model(*model), "model() = f1\nf1() = zero\n");
}

TEST_F(ModelPrinterTest, ANullaryHelperCallPrintsAsItsNameAndIsListed) {
    const std::shared_ptr<const function_definition> helper = make_definition(
        "f1", std::make_shared<expression>(
                  expression{.parameter_types = {}, .root = 10, .nodes = {{10, make_call(zero, {})}}}));
    const std::shared_ptr<const function_definition> model = make_definition(
        "model", std::make_shared<expression>(
                     expression{.parameter_types = {}, .root = 1, .nodes = {{1, make_call(helper, {})}}}));
    EXPECT_EQ(sut.print_model(*model), "model() = f1\nf1() = zero\n");
}

TEST_F(ModelPrinterTest, AHelperReachedTwiceIsPrintedOnce) {
    const std::shared_ptr<const function_definition> helper = make_definition(
        "f1", std::make_shared<expression>(
                  expression{.parameter_types = {}, .root = 10, .nodes = {{10, make_call(zero, {})}}}));
    const std::shared_ptr<const function_definition> model = make_definition(
        "model", std::make_shared<expression>(expression{
                     .parameter_types = {},
                     .root = 1,
                     .nodes = {{1, make_call(add, {2, 3})}, {2, make_call(helper, {})}, {3, make_call(helper, {})}}}));
    EXPECT_EQ(sut.print_model(*model), "model() = add(f1, f1)\nf1() = zero\n");
}

TEST_F(ModelPrinterTest, HelpersAreListedInTheOrderTheyAreFirstReachedIncludingThroughOtherHelpers) {
    const std::shared_ptr<const function_definition> inner = make_definition(
        "f2", std::make_shared<expression>(
                  expression{.parameter_types = {}, .root = 20, .nodes = {{20, make_call(zero, {})}}}));
    const std::shared_ptr<const function_definition> outer = make_definition(
        "f1", std::make_shared<expression>(
                  expression{.parameter_types = {}, .root = 10, .nodes = {{10, make_call(inner, {})}}}));
    const std::shared_ptr<const function_definition> model = make_definition(
        "model", std::make_shared<expression>(
                     expression{.parameter_types = {}, .root = 1, .nodes = {{1, make_call(outer, {})}}}));
    EXPECT_EQ(sut.print_model(*model), "model() = f1\nf1() = f2\nf2() = zero\n");
}
