#include <memory>
#include <string>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/default_definition_unwrapper.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"

namespace {

using definition_t = std::shared_ptr<const function_definition>;

// Bodies of two parameters; their types are never read.
struct DefaultDefinitionUnwrapperTest : public ::testing::Test {
    default_definition_unwrapper sut;
    definition_t callee = make_definition("callee", nullptr);

    static definition_t make_definition(std::string name, std::shared_ptr<expression> body) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = std::move(body)});
    }
    std::shared_ptr<expression> make_call(size_t first, size_t second) {
        return std::make_shared<expression>(expression{
            .parameter_types = {nullptr, nullptr},
            .root = 1,
            .nodes = {{1, node{.content = node::call{.definition = callee, .children = {2, 3}}}},
                      {2, node{.content = node::param{.index = first}}},
                      {3, node{.content = node::param{.index = second}}}}});
    }
};

}

TEST_F(DefaultDefinitionUnwrapperTest, APrimitiveIsItself) {
    EXPECT_EQ(sut.unwrap_definition(callee), callee);
}

TEST_F(DefaultDefinitionUnwrapperTest, ABodyThatHandsItsParametersInOrderToACallIsTheCallee) {
    EXPECT_EQ(sut.unwrap_definition(make_definition("wrapper", make_call(0, 1))), callee);
}

TEST_F(DefaultDefinitionUnwrapperTest, ABodyThatSwapsItsParametersIsItself) {
    const definition_t swapped = make_definition("swapped", make_call(1, 0));
    EXPECT_EQ(sut.unwrap_definition(swapped), swapped);
}

TEST_F(DefaultDefinitionUnwrapperTest, ABodyThatDropsAParameterIsItself) {
    const definition_t dropping = make_definition(
        "dropping", std::make_shared<expression>(expression{
                        .parameter_types = {nullptr, nullptr},
                        .root = 1,
                        .nodes = {{1, node{.content = node::call{.definition = callee, .children = {2}}}},
                                  {2, node{.content = node::param{.index = 0}}}}}));
    EXPECT_EQ(sut.unwrap_definition(dropping), dropping);
}

TEST_F(DefaultDefinitionUnwrapperTest, ABodyThatIsAParamIsItself) {
    const definition_t projection = make_definition(
        "projection", std::make_shared<expression>(expression{
                          .parameter_types = {nullptr},
                          .root = 1,
                          .nodes = {{1, node{.content = node::param{.index = 0}}}}}));
    EXPECT_EQ(sut.unwrap_definition(projection), projection);
}
