#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/dag_input_reader.hpp"

namespace {

// An expression of two bits with a call 3 = f(p0) over 1 = p0, and 4 = p0 too.
struct DagInputReaderTest : public ::testing::Test {
    dag_input_reader sut;
    std::shared_ptr<const function_definition> named = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression read{.parameter_count = 2, .roots = {3}, .nodes = {}};

    void SetUp() override {
        read.nodes.emplace(1, node{.content = node::param{.index = 0}});
        read.nodes.emplace(3, node{.content = node::call{.definition = named, .children = {1}}});
        read.nodes.emplace(4, node{.content = node::param{.index = 0}});
    }
};

}

TEST_F(DagInputReaderTest, TheEdgesNodesComeInTheirOrder) {
    EXPECT_EQ(sut.read_inputs(read, cut_region{.interior = {}, .edges = {3, 1}, .reads_arguments = false}),
              (std::vector<dag_input>{dag_input{.source = node_id{3}}, dag_input{.source = node_id{1}}}));
}

TEST_F(DagInputReaderTest, AnArgumentReadByAParamOfTheInteriorIsThatNodeAndAnotherIsANewParam) {
    EXPECT_EQ(sut.read_inputs(read, cut_region{.interior = {3, 1}, .edges = {}, .reads_arguments = true}),
              (std::vector<dag_input>{dag_input{.source = node_id{1}}, dag_input{.source = node::param{.index = 1}}}));
}

TEST_F(DagInputReaderTest, TheFirstParamOfTheInteriorReadingAnArgumentIsTaken) {
    EXPECT_EQ(sut.read_inputs(read, cut_region{.interior = {4, 1}, .edges = {3}, .reads_arguments = true}),
              (std::vector<dag_input>{dag_input{.source = node_id{3}}, dag_input{.source = node_id{4}},
                                      dag_input{.source = node::param{.index = 1}}}));
}
