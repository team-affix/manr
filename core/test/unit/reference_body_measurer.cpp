#include <map>
#include <memory>
#include <gtest/gtest.h>
#include "infrastructure/reference_body_measurer.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"

namespace {

struct ReferenceBodyMeasurerTest : public ::testing::Test {
    reference_body_measurer sut;
};

}

TEST_F(ReferenceBodyMeasurerTest, APrimitiveIsOneNode) {
    EXPECT_EQ(sut.measure_reference(function_definition{.name = "add", .function_type = nullptr, .callable = {},
                                                        .expression = nullptr}),
              1u);
}

TEST_F(ReferenceBodyMeasurerTest, ADefinitionWithABodyIsOneMoreThanItsBodysNodes) {
    std::map<node_id, node> nodes{{0, node{.content = node::param{.index = 0}}},
                                  {1, node{.content = node::param{.index = 0}}}};
    EXPECT_EQ(sut.measure_reference(function_definition{
                  .name = "bodied", .function_type = nullptr, .callable = {},
                  .expression = std::make_shared<expression>(
                      expression{.parameter_types = {}, .root = 0, .nodes = std::move(nodes)})}),
              3u);
}
