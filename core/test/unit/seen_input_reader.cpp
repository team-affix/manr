#include <any>
#include <string>
#include <typeindex>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/seen_input_reader.hpp"

using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;

namespace {

struct MockFindInputs {
    MOCK_METHOD(cut_inputs, find_inputs, (const cut&));
};

struct MockGetBodyRoot {
    MOCK_METHOD(const node*, get, (body_id), (const));
};

struct MockLocateNode {
    MOCK_METHOD(const node*, locate, (const node*, const position&), (const));
};

struct MockGetNodeOutputColumn {
    MOCK_METHOD(const std::vector<std::any>&, get_node_output_column, (body_id, const node*), (const));
};

struct MockGetContextInputRows {
    MOCK_METHOD(const std::vector<std::vector<std::any>>&, get_context_input_rows, (body_id), (const));
};

struct SeenInputReaderTest : public ::testing::Test {
    MockFindInputs find_inputs;
    NiceMock<MockGetBodyRoot> get_body_root;
    NiceMock<MockLocateNode> locate_node;
    MockGetNodeOutputColumn get_node_output_column;
    MockGetContextInputRows get_context_input_rows;
    seen_input_reader<MockFindInputs, MockGetBodyRoot, MockLocateNode, MockGetNodeOutputColumn,
                      MockGetContextInputRows> sut{
        find_inputs, get_body_root, locate_node, get_node_output_column, get_context_input_rows};

    function_definition length{
        .name = "length",
        .signature = {.parameter_types = {typeid(std::string)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    function_definition model{
        .name = "model",
        .signature = {.parameter_types = {typeid(int), typeid(std::string)}, .return_type = typeid(int)},
        .implementation = body_id{4},
    };

    node x{.content = node::param{.index = 0}};
    node s{.content = node::param{.index = 1}};
    node length_s{.content = node::call{.definition = &length, .children = {&s}}};
    node top{.content = node::call{.definition = &add, .children = {&x, &length_s}}};
    position at_top{.steps = {}};
    position at_length_s{.steps = {1}};
    position at_s{.steps = {1, 0}};
    cut whole{.body = &model, .root = at_top, .frontier = {at_length_s}};

    const std::vector<std::any> top_column{std::any(7), std::any(9)};
    const std::vector<std::any> length_column{std::any(2), std::any(5)};
    const std::vector<std::vector<std::any>> argument_rows{
        {std::any(5), std::any(std::string("ab"))},
        {std::any(4), std::any(std::string("abcde"))},
    };

    void SetUp() override {
        ON_CALL(get_body_root, get(4)).WillByDefault(Return(&top));
        ON_CALL(locate_node, locate(&top, at_top)).WillByDefault(Return(&top));
        ON_CALL(locate_node, locate(&top, at_length_s)).WillByDefault(Return(&length_s));
        ON_CALL(locate_node, locate(&top, at_s)).WillByDefault(Return(&s));
    }
};

}

TEST_F(SeenInputReaderTest, PositionsAreLocatedInTheBodysCurrentSyntax) {
    node other_top{.content = node::call{.definition = &add, .children = {&x, &x}}};
    EXPECT_CALL(find_inputs, find_inputs(whole))
        .WillOnce(Return(cut_inputs{.edges = {at_length_s}, .reads_arguments = false}));
    EXPECT_CALL(get_body_root, get(4)).WillOnce(Return(&other_top));
    EXPECT_CALL(locate_node, locate(&other_top, at_top)).WillOnce(Return(&top));
    EXPECT_CALL(locate_node, locate(&other_top, at_length_s)).WillOnce(Return(&length_s));
    EXPECT_CALL(get_node_output_column, get_node_output_column(4, &top)).WillOnce(ReturnRef(top_column));
    EXPECT_CALL(get_node_output_column, get_node_output_column(4, &length_s)).WillOnce(ReturnRef(length_column));
    sut.read_seen_inputs(whole);
}

TEST_F(SeenInputReaderTest, OutputsAreTheRootsColumn) {
    EXPECT_CALL(find_inputs, find_inputs(whole)).WillOnce(Return(cut_inputs{.edges = {}, .reads_arguments = false}));
    EXPECT_CALL(get_node_output_column, get_node_output_column(4, &top)).WillOnce(ReturnRef(top_column));
    const data_set found = sut.read_seen_inputs(whole);
    ASSERT_EQ(found.outputs.size(), 2u);
    EXPECT_EQ(std::any_cast<int>(found.outputs[1]), 9);
    EXPECT_EQ(found.output_type, std::type_index(typeid(int)));
}

TEST_F(SeenInputReaderTest, EachRowHoldsTheEdgeOutputsThenTheArguments) {
    EXPECT_CALL(find_inputs, find_inputs(whole))
        .WillOnce(Return(cut_inputs{.edges = {at_length_s}, .reads_arguments = true}));
    EXPECT_CALL(get_node_output_column, get_node_output_column(4, &top)).WillOnce(ReturnRef(top_column));
    EXPECT_CALL(get_node_output_column, get_node_output_column(4, &length_s)).WillOnce(ReturnRef(length_column));
    EXPECT_CALL(get_context_input_rows, get_context_input_rows(4)).WillOnce(ReturnRef(argument_rows));
    const data_set found = sut.read_seen_inputs(whole);
    ASSERT_EQ(found.inputs.size(), 2u);
    ASSERT_EQ(found.inputs[1].size(), 3u);
    EXPECT_EQ(std::any_cast<int>(found.inputs[1][0]), 5);
    EXPECT_EQ(std::any_cast<int>(found.inputs[1][1]), 4);
    EXPECT_EQ(std::any_cast<std::string>(found.inputs[1][2]), "abcde");
}

TEST_F(SeenInputReaderTest, InputTypesFollowTheProducersAndTheBodySignature) {
    EXPECT_CALL(find_inputs, find_inputs(whole))
        .WillOnce(Return(cut_inputs{.edges = {at_length_s, at_s}, .reads_arguments = true}));
    EXPECT_CALL(get_node_output_column, get_node_output_column(4, &top)).WillOnce(ReturnRef(top_column));
    EXPECT_CALL(get_node_output_column, get_node_output_column(4, &length_s)).WillOnce(ReturnRef(length_column));
    EXPECT_CALL(get_node_output_column, get_node_output_column(4, &s)).WillOnce(ReturnRef(length_column));
    EXPECT_CALL(get_context_input_rows, get_context_input_rows(4)).WillOnce(ReturnRef(argument_rows));
    const data_set found = sut.read_seen_inputs(whole);
    EXPECT_EQ(found.input_types, (std::vector<std::type_index>{
        typeid(int), typeid(std::string), typeid(int), typeid(std::string)}));
}

TEST_F(SeenInputReaderTest, ACutThatReadsNoArgumentsNeverAsksForThem) {
    EXPECT_CALL(find_inputs, find_inputs(whole))
        .WillOnce(Return(cut_inputs{.edges = {at_length_s}, .reads_arguments = false}));
    EXPECT_CALL(get_node_output_column, get_node_output_column(4, &top)).WillOnce(ReturnRef(top_column));
    EXPECT_CALL(get_node_output_column, get_node_output_column(4, &length_s)).WillOnce(ReturnRef(length_column));
    EXPECT_CALL(get_context_input_rows, get_context_input_rows(::testing::_)).Times(0);
    const data_set found = sut.read_seen_inputs(whole);
    ASSERT_EQ(found.inputs.size(), 2u);
    ASSERT_EQ(found.inputs[0].size(), 1u);
    EXPECT_EQ(std::any_cast<int>(found.inputs[0][0]), 2);
    EXPECT_EQ(found.input_types, (std::vector<std::type_index>{typeid(int)}));
}

TEST_F(SeenInputReaderTest, ACutWithNoInputsGetsOneEmptyRowPerOutput) {
    EXPECT_CALL(find_inputs, find_inputs(whole)).WillOnce(Return(cut_inputs{.edges = {}, .reads_arguments = false}));
    EXPECT_CALL(get_node_output_column, get_node_output_column(4, &top)).WillOnce(ReturnRef(top_column));
    const data_set found = sut.read_seen_inputs(whole);
    ASSERT_EQ(found.inputs.size(), 2u);
    EXPECT_TRUE(found.inputs[0].empty());
    EXPECT_TRUE(found.input_types.empty());
}
