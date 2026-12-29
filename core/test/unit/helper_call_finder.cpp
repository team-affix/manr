#include <memory>
#include <variant>
#include <gtest/gtest.h>
#include "infrastructure/helper_call_finder.hpp"

namespace {

// 1 is a param, 2 calls the primitive `not` on it, and 3 calls the helper `h` on it.
struct HelperCallFinderTest : public ::testing::Test {
    helper_call_finder sut;
    std::shared_ptr<const function_definition> not_definition = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(
        function_definition{.name = "h", .parameter_count = 1, .callable = {},
                            .expression = std::make_shared<expression>(
                                expression{.parameter_count = 1, .roots = {}, .nodes = {}})});
    expression model{.parameter_count = 1,
                     .roots = {2, 3},
                     .nodes = {{1, node{.content = node::param{.index = 0}}},
                               {2, node{.content = node::call{.definition = not_definition, .children = {1}}}},
                               {3, node{.content = node::call{.definition = helper, .children = {1}}}}}};
};

}

TEST_F(HelperCallFinderTest, AParamMakesNoCall) {
    EXPECT_EQ(sut.find_helper_call(model, 1), nullptr);
}

TEST_F(HelperCallFinderTest, ACallOfAPrimitiveIsNoHelperCall) {
    EXPECT_EQ(sut.find_helper_call(model, 2), nullptr);
}

TEST_F(HelperCallFinderTest, ACallOfADefinitionWithAnExpressionIsFoundInPlace) {
    EXPECT_EQ(sut.find_helper_call(model, 3), &std::get<node::call>(model.nodes.at(3).content));
}
