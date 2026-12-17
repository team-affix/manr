#include <memory>
#include <string>
#include <gtest/gtest.h>
#include "infrastructure/dag_model_printer.hpp"

namespace {

// Definitions `and` and `not` with no syntax, and a helper `h(x0) = not(x0)` with its own syntax.
struct DagModelPrinterTest : public ::testing::Test {
    dag_model_printer sut;
    std::shared_ptr<const function_definition> conjunction = std::make_shared<const function_definition>(
        function_definition{.name = "and", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> negation = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> truth = std::make_shared<const function_definition>(
        function_definition{.name = "true", .parameter_count = 0, .callable = {}, .expression = nullptr});

    std::shared_ptr<const function_definition> make_model(expression e) {
        return std::make_shared<const function_definition>(function_definition{
            .name = "model", .parameter_count = e.parameter_count, .callable = {},
            .expression = std::make_shared<expression>(std::move(e))});
    }
};

}

TEST_F(DagModelPrinterTest, ANodeReadOnceIsPrintedInPlace) {
    expression e{.parameter_count = 2, .roots = {3}, .nodes = {}};
    e.nodes.emplace(1, node{.content = node::param{.index = 0}});
    e.nodes.emplace(2, node{.content = node::param{.index = 1}});
    e.nodes.emplace(3, node{.content = node::call{.definition = conjunction, .children = {1, 2}}});
    EXPECT_EQ(sut.print_model(*make_model(e)), "y0 = and(x0, x1)\n");
}

TEST_F(DagModelPrinterTest, ACallReadTwiceIsPrintedOnceOnItsOwnLineAndReadByName) {
    expression e{.parameter_count = 1, .roots = {3, 4}, .nodes = {}};
    e.nodes.emplace(1, node{.content = node::param{.index = 0}});
    e.nodes.emplace(2, node{.content = node::call{.definition = negation, .children = {1}}});
    e.nodes.emplace(3, node{.content = node::call{.definition = conjunction, .children = {2, 2}}});
    e.nodes.emplace(4, node{.content = node::call{.definition = negation, .children = {3}}});
    EXPECT_EQ(sut.print_model(*make_model(e)), "s0 = not(x0)\ns1 = and(s0, s0)\ny0 = s1\ny1 = not(s1)\n");
}

TEST_F(DagModelPrinterTest, ParamsAndNullaryCallsAreAlwaysPrintedInPlace) {
    expression e{.parameter_count = 1, .roots = {3}, .nodes = {}};
    e.nodes.emplace(1, node{.content = node::param{.index = 0}});
    e.nodes.emplace(2, node{.content = node::call{.definition = truth, .children = {}}});
    e.nodes.emplace(3, node{.content = node::call{.definition = conjunction, .children = {2, 2}}});
    e.roots = {3, 1};
    EXPECT_EQ(sut.print_model(*make_model(e)), "y0 = and(true, true)\ny1 = x0\n");
}

TEST_F(DagModelPrinterTest, AHelperIsPrintedAfterTheOutputs) {
    const std::shared_ptr<expression> body =
        std::make_shared<expression>(expression{.parameter_count = 1, .roots = {2}, .nodes = {}});
    body->nodes.emplace(1, node{.content = node::param{.index = 0}});
    body->nodes.emplace(2, node{.content = node::call{.definition = negation, .children = {1}}});
    const std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(
        function_definition{.name = "h", .parameter_count = 1, .callable = {}, .expression = body});
    expression e{.parameter_count = 1, .roots = {2}, .nodes = {}};
    e.nodes.emplace(1, node{.content = node::param{.index = 0}});
    e.nodes.emplace(2, node{.content = node::call{.definition = helper, .children = {1}}});
    EXPECT_EQ(sut.print_model(*make_model(e)), "y0 = h(x0)\nh(x0) = not(x0)\n");
}
