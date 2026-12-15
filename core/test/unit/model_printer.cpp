#include <memory>
#include <gtest/gtest.h>
#include "infrastructure/model_printer.hpp"

namespace {

// Primitives `and` and `true`; helpers are made per test. Node IDs are unique across expressions.
struct ModelPrinterTest : public ::testing::Test {
    model_printer sut;

    std::shared_ptr<const function_definition> and_definition = make_definition("and", 2, nullptr);
    std::shared_ptr<const function_definition> true_definition = make_definition("true", 0, nullptr);

    static std::shared_ptr<const function_definition> make_definition(const char* name, size_t parameter_count,
                                                                      std::shared_ptr<expression> defined) {
        return std::make_shared<const function_definition>(function_definition{
            .name = name, .parameter_count = parameter_count, .callable = {}, .expression = defined});
    }
    static std::shared_ptr<const function_definition> make_model(expression defined) {
        return make_definition("model", defined.parameter_count, std::make_shared<expression>(std::move(defined)));
    }
    static node make_call(std::shared_ptr<const function_definition> called, std::vector<node_id> children) {
        return node{.content = node::call{.definition = std::move(called), .children = std::move(children)}};
    }
    static node make_param(size_t index) {
        return node{.content = node::param{.index = index}};
    }
};

}

TEST_F(ModelPrinterTest, AModelsRootPrintsAsTheFirstOutputAndItsTree) {
    const std::shared_ptr<const function_definition> model = make_model(expression{
        .parameter_count = 2,
        .roots = {1},
        .nodes = {{1, make_call(and_definition, {2, 3})}, {2, make_param(0)}, {3, make_param(1)}}});
    EXPECT_EQ(sut.print_model(*model), "y0 = and(x0, x1)\n");
}

TEST_F(ModelPrinterTest, AModelWithTwoRootsPrintsTwoOutputLinesInRootOrder) {
    const std::shared_ptr<const function_definition> model = make_model(expression{
        .parameter_count = 2,
        .roots = {4, 1},
        .nodes = {{1, make_call(and_definition, {2, 3})},
                  {2, make_param(0)},
                  {3, make_param(1)},
                  {4, make_param(1)}}});
    EXPECT_EQ(sut.print_model(*model), "y0 = x1\ny1 = and(x0, x1)\n");
}

TEST_F(ModelPrinterTest, ANullaryCallPrintsAsTheDefinitionsName) {
    const std::shared_ptr<const function_definition> model = make_model(expression{
        .parameter_count = 1,
        .roots = {1},
        .nodes = {{1, make_call(and_definition, {2, 3})}, {2, make_call(true_definition, {})}, {3, make_param(0)}}});
    EXPECT_EQ(sut.print_model(*model), "y0 = and(true, x0)\n");
}

TEST_F(ModelPrinterTest, NestedCallsPrintNested) {
    const std::shared_ptr<const function_definition> model = make_model(expression{
        .parameter_count = 1,
        .roots = {1},
        .nodes = {{1, make_call(and_definition, {2, 3})},
                  {2, make_call(and_definition, {4, 5})},
                  {3, make_param(0)},
                  {4, make_param(0)},
                  {5, make_call(true_definition, {})}}});
    EXPECT_EQ(sut.print_model(*model), "y0 = and(and(x0, true), x0)\n");
}

TEST_F(ModelPrinterTest, ACalledHelperIsPrintedOnItsOwnLineWithItsParamsAfterTheModel) {
    const std::shared_ptr<const function_definition> helper = make_definition(
        "f1", 2, std::make_shared<expression>(expression{
                     .parameter_count = 2,
                     .roots = {10},
                     .nodes = {{10, make_call(and_definition, {11, 12})}, {11, make_param(1)}, {12, make_param(0)}}}));
    const std::shared_ptr<const function_definition> model = make_model(expression{
        .parameter_count = 1,
        .roots = {1},
        .nodes = {{1, make_call(helper, {2, 3})}, {2, make_param(0)}, {3, make_param(0)}}});
    EXPECT_EQ(sut.print_model(*model), "y0 = f1(x0, x0)\nf1(x0, x1) = and(x1, x0)\n");
}

TEST_F(ModelPrinterTest, AHelperWithNoParamsPrintsEmptyParentheses) {
    const std::shared_ptr<const function_definition> helper = make_definition(
        "f1", 0, std::make_shared<expression>(
                     expression{.parameter_count = 0, .roots = {10}, .nodes = {{10, make_call(true_definition, {})}}}));
    const std::shared_ptr<const function_definition> model = make_model(
        expression{.parameter_count = 0, .roots = {1}, .nodes = {{1, make_call(helper, {})}}});
    EXPECT_EQ(sut.print_model(*model), "y0 = f1\nf1() = true\n");
}

TEST_F(ModelPrinterTest, AHelperReachedTwiceIsPrintedOnce) {
    const std::shared_ptr<const function_definition> helper = make_definition(
        "f1", 0, std::make_shared<expression>(
                     expression{.parameter_count = 0, .roots = {10}, .nodes = {{10, make_call(true_definition, {})}}}));
    const std::shared_ptr<const function_definition> model = make_model(expression{
        .parameter_count = 0,
        .roots = {1},
        .nodes = {{1, make_call(and_definition, {2, 3})}, {2, make_call(helper, {})}, {3, make_call(helper, {})}}});
    EXPECT_EQ(sut.print_model(*model), "y0 = and(f1, f1)\nf1() = true\n");
}

TEST_F(ModelPrinterTest, AHelperSharedByTwoRootsIsPrintedOnceAfterBothOutputs) {
    const std::shared_ptr<const function_definition> helper = make_definition(
        "f1", 0, std::make_shared<expression>(
                     expression{.parameter_count = 0, .roots = {10}, .nodes = {{10, make_call(true_definition, {})}}}));
    const std::shared_ptr<const function_definition> model = make_model(expression{
        .parameter_count = 0, .roots = {1, 2}, .nodes = {{1, make_call(helper, {})}, {2, make_call(helper, {})}}});
    EXPECT_EQ(sut.print_model(*model), "y0 = f1\ny1 = f1\nf1() = true\n");
}

TEST_F(ModelPrinterTest, HelpersAreListedInTheOrderTheyAreFirstReachedIncludingThroughOtherHelpers) {
    const std::shared_ptr<const function_definition> inner = make_definition(
        "f2", 0, std::make_shared<expression>(
                     expression{.parameter_count = 0, .roots = {20}, .nodes = {{20, make_call(true_definition, {})}}}));
    const std::shared_ptr<const function_definition> outer = make_definition(
        "f1", 0, std::make_shared<expression>(
                     expression{.parameter_count = 0, .roots = {10}, .nodes = {{10, make_call(inner, {})}}}));
    const std::shared_ptr<const function_definition> model = make_model(
        expression{.parameter_count = 0, .roots = {1}, .nodes = {{1, make_call(outer, {})}}});
    EXPECT_EQ(sut.print_model(*model), "y0 = f1\nf1() = f2\nf2() = true\n");
}
