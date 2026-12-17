#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/dag_input_reader.hpp"

namespace {

// An expression of two bits with a call 3 = f(p0) over 1 = p0.
struct DagInputReaderTest : public ::testing::Test {
    dag_input_reader sut;
    std::shared_ptr<const function_definition> named = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression read{.parameter_count = 2, .roots = {3}, .nodes = {}};

    void SetUp() override {
        read.nodes.emplace(1, node{.content = node::param{.index = 0}});
        read.nodes.emplace(3, node{.content = node::call{.definition = named, .children = {1}}});
    }
};

}

TEST_F(DagInputReaderTest, TheEdgesContentsComeInTheirOrder) {
    EXPECT_EQ(sut.read_inputs(read, cut_region{.interior = {}, .edges = {3, 1}, .reads_arguments = false}),
              (std::vector<node>{read.nodes.at(3), read.nodes.at(1)}));
}

TEST_F(DagInputReaderTest, ACutReadingTheArgumentsTakesAParamForEachAfterTheEdges) {
    EXPECT_EQ(sut.read_inputs(read, cut_region{.interior = {}, .edges = {1}, .reads_arguments = true}),
              (std::vector<node>{read.nodes.at(1), node{.content = node::param{.index = 0}},
                                 node{.content = node::param{.index = 1}}}));
}
