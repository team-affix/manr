#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/helper_finder.hpp"

namespace {

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

// `primitive` has no expression. `inner` reads its argument; `middle` calls `inner` twice; `outer` calls `middle` and
// `inner`.
struct HelperFinderTest : public ::testing::Test {
    helper_finder sut;

    std::shared_ptr<const function_definition> primitive = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> inner = std::make_shared<const function_definition>(function_definition{
        .name = "inner",
        .parameter_count = 1,
        .callable = {},
        .expression = std::make_shared<expression>(expression{
            .parameter_count = 1, .roots = {10}, .nodes = {{10, node{.content = node::param{.index = 0}}}}})});
    std::shared_ptr<const function_definition> middle = std::make_shared<const function_definition>(function_definition{
        .name = "middle",
        .parameter_count = 1,
        .callable = {},
        .expression = std::make_shared<expression>(expression{
            .parameter_count = 1,
            .roots = {20},
            .nodes = {{20, node{.content = node::call{.definition = primitive, .children = {21}}}},
                      {21, node{.content = node::call{.definition = inner, .children = {22}}}},
                      {22, node{.content = node::call{.definition = inner, .children = {23}}}},
                      {23, node{.content = node::param{.index = 0}}}}})});
    std::shared_ptr<const function_definition> outer = std::make_shared<const function_definition>(function_definition{
        .name = "outer",
        .parameter_count = 1,
        .callable = {},
        .expression = std::make_shared<expression>(expression{
            .parameter_count = 1,
            .roots = {30},
            .nodes = {{30, node{.content = node::call{.definition = middle, .children = {31}}}},
                      {31, node{.content = node::call{.definition = inner, .children = {32}}}},
                      {32, node{.content = node::param{.index = 0}}}}})});
};

}

TEST_F(HelperFinderTest, AModelOfParamsAndPrimitivesHasNoHelper) {
    const expression model{.parameter_count = 1,
                           .roots = {1},
                           .nodes = {{1, node{.content = node::call{.definition = primitive, .children = {2}}}},
                                     {2, node{.content = node::param{.index = 0}}}}};
    EXPECT_TRUE(sut.find_helpers(model).empty());
}

TEST_F(HelperFinderTest, AHelperTheModelCallsIsFound) {
    const expression model{.parameter_count = 1,
                           .roots = {1},
                           .nodes = {{1, node{.content = node::call{.definition = inner, .children = {2}}}},
                                     {2, node{.content = node::param{.index = 0}}}}};
    EXPECT_EQ(sut.find_helpers(model), (definitions_t{inner}));
}

TEST_F(HelperFinderTest, AHelperCalledSeveralTimesIsFoundOnce) {
    const expression model{.parameter_count = 1,
                           .roots = {1, 3},
                           .nodes = {{1, node{.content = node::call{.definition = inner, .children = {2}}}},
                                     {2, node{.content = node::param{.index = 0}}},
                                     {3, node{.content = node::call{.definition = inner, .children = {4}}}},
                                     {4, node{.content = node::param{.index = 0}}}}};
    EXPECT_EQ(sut.find_helpers(model), (definitions_t{inner}));
}

TEST_F(HelperFinderTest, HelpersCalledThroughOtherHelpersAreFoundOnceEachInTheOrderFirstReached) {
    const expression model{.parameter_count = 1,
                           .roots = {1},
                           .nodes = {{1, node{.content = node::call{.definition = outer, .children = {2}}}},
                                     {2, node{.content = node::param{.index = 0}}}}};
    EXPECT_EQ(sut.find_helpers(model), (definitions_t{outer, middle, inner}));
}

TEST_F(HelperFinderTest, AHelperTheModelCallsAfterReachingItThroughAnotherIsNotFoundAgain) {
    const expression model{.parameter_count = 1,
                           .roots = {1, 3},
                           .nodes = {{1, node{.content = node::call{.definition = middle, .children = {2}}}},
                                     {2, node{.content = node::param{.index = 0}}},
                                     {3, node{.content = node::call{.definition = inner, .children = {4}}}},
                                     {4, node{.content = node::param{.index = 0}}}}};
    EXPECT_EQ(sut.find_helpers(model), (definitions_t{middle, inner}));
}
