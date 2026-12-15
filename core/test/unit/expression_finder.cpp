#include <algorithm>
#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/expression_finder.hpp"

namespace {

// The model calls `left` and `right`; both call `shared`, which calls the primitive `and`. Node IDs:
// model 1-3, left 10-11, right 20-21, shared 30.
struct ExpressionFinderTest : public ::testing::Test {
    expression_finder sut;

    std::shared_ptr<const function_definition> and_definition = make_definition("and", nullptr);
    std::shared_ptr<expression> shared_expression = std::make_shared<expression>(expression{
        .parameter_count = 0, .roots = {30}, .nodes = {{30, node{.content = node::call{.definition = and_definition, .children = {}}}}}});
    std::shared_ptr<const function_definition> shared = make_definition("shared", shared_expression);
    std::shared_ptr<expression> left_expression = std::make_shared<expression>(expression{
        .parameter_count = 1,
        .roots = {10},
        .nodes = {{10, node{.content = node::call{.definition = shared, .children = {}}}},
                  {11, node{.content = node::param{.index = 0}}}}});
    std::shared_ptr<const function_definition> left = make_definition("left", left_expression);
    std::shared_ptr<expression> right_expression = std::make_shared<expression>(expression{
        .parameter_count = 0,
        .roots = {20},
        .nodes = {{20, node{.content = node::call{.definition = and_definition, .children = {21}}}},
                  {21, node{.content = node::call{.definition = shared, .children = {}}}}}});
    std::shared_ptr<const function_definition> right = make_definition("right", right_expression);
    expression model{.parameter_count = 1,
                     .roots = {1},
                     .nodes = {{1, node{.content = node::call{.definition = and_definition, .children = {2, 3}}}},
                               {2, node{.content = node::call{.definition = left, .children = {}}}},
                               {3, node{.content = node::call{.definition = right, .children = {}}}}}};

    static std::shared_ptr<const function_definition> make_definition(const char* name,
                                                                      std::shared_ptr<expression> defined) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .parameter_count = 0, .callable = {}, .expression = defined});
    }
};

}

TEST_F(ExpressionFinderTest, AnExpressionReachingNothingFindsOnlyItself) {
    EXPECT_EQ(sut.find_expressions(*shared_expression, {}), (std::vector<expression*>{shared_expression.get()}));
}

TEST_F(ExpressionFinderTest, TheStartingExpressionComesFirst) {
    EXPECT_EQ(sut.find_expressions(model, {}).front(), &model);
}

TEST_F(ExpressionFinderTest, ExpressionsAreFoundThroughCalls) {
    const std::vector<expression*> found = sut.find_expressions(model, {});
    EXPECT_NE(std::find(found.begin(), found.end(), left_expression.get()), found.end());
    EXPECT_NE(std::find(found.begin(), found.end(), right_expression.get()), found.end());
}

TEST_F(ExpressionFinderTest, ExpressionsAreFoundThroughOtherExpressions) {
    const std::vector<expression*> found = sut.find_expressions(*left_expression, {});
    EXPECT_EQ(found, (std::vector<expression*>{left_expression.get(), shared_expression.get()}));
}

TEST_F(ExpressionFinderTest, AnExpressionReachedTwiceIsFoundOnce) {
    const std::vector<expression*> found = sut.find_expressions(model, {});
    EXPECT_EQ(found.size(), 4u);
    EXPECT_EQ(std::count(found.begin(), found.end(), shared_expression.get()), 1);
}

TEST_F(ExpressionFinderTest, ExpressionsAreFoundDepthFirstInNodeOrder) {
    EXPECT_EQ(sut.find_expressions(model, {}),
              (std::vector<expression*>{&model, left_expression.get(), shared_expression.get(),
                                        right_expression.get()}));
}

TEST_F(ExpressionFinderTest, PrimitivesReachNoExpression) {
    expression primitive_only{.parameter_count = 0,
                              .roots = {40},
                              .nodes = {{40, node{.content = node::call{.definition = and_definition, .children = {41}}}},
                                        {41, node{.content = node::call{.definition = and_definition, .children = {}}}}}};
    EXPECT_EQ(sut.find_expressions(primitive_only, {}), (std::vector<expression*>{&primitive_only}));
}

TEST_F(ExpressionFinderTest, WhatOnlyAnIgnoredNodeReachesIsNotFound) {
    EXPECT_EQ(sut.find_expressions(model, {2}),
              (std::vector<expression*>{&model, right_expression.get(), shared_expression.get()}));
}

TEST_F(ExpressionFinderTest, WhatAnotherNodeStillReachesIsFoundDespiteAnIgnoredNode) {
    const std::vector<expression*> found = sut.find_expressions(model, {10});
    EXPECT_EQ(found, (std::vector<expression*>{&model, left_expression.get(), right_expression.get(),
                                               shared_expression.get()}));
}

TEST_F(ExpressionFinderTest, IgnoredNodesArePassedOverInReachedExpressionsToo) {
    EXPECT_EQ(sut.find_expressions(model, {10, 21}),
              (std::vector<expression*>{&model, left_expression.get(), right_expression.get()}));
}
