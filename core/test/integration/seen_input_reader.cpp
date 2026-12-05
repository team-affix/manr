#include <any>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/cut_input_finder.hpp"
#include "infrastructure/evaluator.hpp"
#include "infrastructure/function_pool.hpp"
#include "infrastructure/node_locator.hpp"
#include "infrastructure/node_pool.hpp"
#include "infrastructure/seen_input_reader.hpp"
#include "infrastructure/trace.hpp"

namespace {

// model(x, y) = add(mul(x, x), 4), traced on three rows.
struct SeenInputReaderIntegrationTest : public ::testing::Test {
    node_pool nodes;
    function_pool bodies;
    trace record;
    evaluator<function_pool, trace, trace> evaluate{bodies, record, record};
    node_locator locator;
    cut_input_finder<function_pool, node_locator> finder{bodies, locator};
    seen_input_reader<cut_input_finder<function_pool, node_locator>, function_pool, node_locator, trace, trace> sut{
        finder, bodies, locator, record, record};

    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any* args) {
            return std::any(std::any_cast<int>(args[0]) + std::any_cast<int>(args[1]));
        }),
    };
    function_definition mul{
        .name = "mul",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any* args) {
            return std::any(std::any_cast<int>(args[0]) * std::any_cast<int>(args[1]));
        }),
    };
    function_definition four{
        .name = "4",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any*) { return std::any(4); }),
    };

    const node* x = nodes.intern(node{.content = node::param{.index = 0}});
    const node* literal = nodes.intern(node{.content = node::call{.definition = &four, .children = {}}});
    const node* square = nodes.intern(node{.content = node::call{.definition = &mul, .children = {x, x}}});
    const node* root = nodes.intern(node{.content = node::call{.definition = &add, .children = {square, literal}}});
    body_id model_id = bodies.insert(root);
    function_definition model{
        .name = "model",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = model_id,
    };
    // add(mul(x, x), 4) with both of add's edges severed.
    cut internal{.body = &model, .root = {.steps = {}}, .frontier = {{.steps = {0}}, {.steps = {1}}}};

    void SetUp() override {
        for (const int value : {1, 2, 3})
            evaluate.evaluate(model_id, root, {std::any(value), std::any(10 * value)});
    }
};

}

TEST_F(SeenInputReaderIntegrationTest, AnInternalCutReadsTheColumnBeneathItAndTheTopsOutputs) {
    const data_set found = sut.read_seen_inputs(internal);
    ASSERT_EQ(found.inputs.size(), 3u);
    for (size_t row = 0; row < 3; ++row) {
        const int value = static_cast<int>(row) + 1;
        ASSERT_EQ(found.inputs[row].size(), 2u);
        EXPECT_EQ(std::any_cast<int>(found.inputs[row][0]), value * value);
        EXPECT_EQ(std::any_cast<int>(found.inputs[row][1]), 4);
        EXPECT_EQ(std::any_cast<int>(found.outputs[row]), value * value + 4);
    }
}

TEST_F(SeenInputReaderIntegrationTest, AConstantCutReadsEveryArgumentEvenOnesNoParamReads) {
    const data_set found = sut.read_seen_inputs(cut{.body = &model, .root = {.steps = {1}}, .frontier = {}});
    ASSERT_EQ(found.inputs.size(), 3u);
    ASSERT_EQ(found.inputs[2].size(), 2u);
    EXPECT_EQ(std::any_cast<int>(found.inputs[2][0]), 3);
    EXPECT_EQ(std::any_cast<int>(found.inputs[2][1]), 30);
    EXPECT_EQ(std::any_cast<int>(found.outputs[2]), 4);
}

TEST_F(SeenInputReaderIntegrationTest, TheWholeModelSeesTheData) {
    const data_set found = sut.read_seen_inputs(cut{.body = &model, .root = {.steps = {}}, .frontier = {}});
    ASSERT_EQ(found.inputs.size(), 3u);
    EXPECT_EQ(std::any_cast<int>(found.inputs[1][0]), 2);
    EXPECT_EQ(std::any_cast<int>(found.inputs[1][1]), 20);
    EXPECT_EQ(std::any_cast<int>(found.outputs[1]), 8);
}

TEST_F(SeenInputReaderIntegrationTest, SeveringOneOccurrenceReadsItsColumnThenTheArguments) {
    const data_set found = sut.read_seen_inputs(
        cut{.body = &model, .root = {.steps = {0}}, .frontier = {{.steps = {0, 1}}}});
    ASSERT_EQ(found.inputs.size(), 3u);
    ASSERT_EQ(found.inputs[1].size(), 3u);
    EXPECT_EQ(std::any_cast<int>(found.inputs[1][0]), 2);
    EXPECT_EQ(std::any_cast<int>(found.inputs[1][1]), 2);
    EXPECT_EQ(std::any_cast<int>(found.inputs[1][2]), 20);
    EXPECT_EQ(std::any_cast<int>(found.outputs[1]), 4);
}
