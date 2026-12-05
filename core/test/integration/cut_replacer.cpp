#include <any>
#include <functional>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/candidate_checker.hpp"
#include "infrastructure/cut_input_finder.hpp"
#include "infrastructure/cut_replacer.hpp"
#include "infrastructure/context_input_row_table.hpp"
#include "infrastructure/function_pool.hpp"
#include "infrastructure/node_locator.hpp"
#include "infrastructure/node_output_column_table.hpp"
#include "infrastructure/node_pool.hpp"
#include "infrastructure/node_replacer.hpp"
#include "infrastructure/node_substituter.hpp"
#include "infrastructure/seen_input_reader.hpp"
#include "runtime/evaluator_runtime.hpp"
#include "runtime/tracing_evaluator_runtime.hpp"
#include "infrastructure/type_table.hpp"

namespace {

// The whole rule, end to end: trace a model on the data, read a cut, check a candidate, replace the cut, and confirm
// the rewritten model still gives the labels.
struct CutReplacerIntegrationTest : public ::testing::Test {
    node_pool nodes;
    function_pool bodies;
    context_input_row_table context_input_rows;
    node_output_column_table node_output_columns;
    type_table types;
    tracing_evaluator_runtime tracing{bodies, context_input_rows, node_output_columns};
    evaluator_runtime checking{bodies};
    node_locator locator;
    cut_input_finder<function_pool, node_locator> finder{bodies, locator};
    seen_input_reader<cut_input_finder<function_pool, node_locator>, function_pool, node_locator,
                      node_output_column_table, context_input_row_table> reader{
        finder, bodies, locator, node_output_columns, context_input_rows};
    candidate_checker<evaluator_runtime, type_table> checker{checking, types};
    node_substituter<node_pool> substituter{nodes};
    node_replacer<node_pool> replacer{nodes};
    cut_replacer<function_pool, cut_input_finder<function_pool, node_locator>, node_locator, node_pool,
                 node_substituter<node_pool>, node_replacer<node_pool>, function_pool> sut{
        bodies, finder, locator, nodes, substituter, replacer, bodies};

    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any* args) {
            return std::any(std::any_cast<int>(args[0]) + std::any_cast<int>(args[1]));
        }),
    };
    function_definition sub{
        .name = "sub",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any* args) {
            return std::any(std::any_cast<int>(args[0]) - std::any_cast<int>(args[1]));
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

    const node* p0 = param(0);
    const node* p1 = param(1);
    body_id model_id = bodies.insert(p0);
    function_definition model{
        .name = "model",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = model_id,
    };
    std::vector<std::vector<std::any>> rows;

    void SetUp() override {
        types.insert(typeid(int), type{
            .equals = [](const std::any& left, const std::any& right) {
                return std::any_cast<int>(left) == std::any_cast<int>(right);
            },
            .hash = [](const std::any& value) { return std::hash<int>{}(std::any_cast<int>(value)); },
        });
    }

    const node* param(size_t index) { return nodes.intern(node{.content = node::param{.index = index}}); }
    const node* call(const function_definition* definition, std::vector<const node*> children) {
        return nodes.intern(node{.content = node::call{.definition = definition, .children = children}});
    }

    std::vector<int> trace_outputs(const node* root) {
        bodies.set(model_id, root);
        std::vector<int> outputs;
        for (const std::vector<std::any>& row : rows)
            outputs.push_back(std::any_cast<int>(tracing.evaluate(model_id, root, row)));
        return outputs;
    }

    std::vector<int> outputs_now() {
        evaluator_runtime again{bodies};
        std::vector<int> outputs;
        for (const std::vector<std::any>& row : rows)
            outputs.push_back(std::any_cast<int>(again.evaluate(model_id, bodies.get(model_id), row)));
        return outputs;
    }
};

}

TEST_F(CutReplacerIntegrationTest, ReplacingAnInternalCutKeepsTheModelsOutputs) {
    rows = {{std::any(1), std::any(5)}, {std::any(2), std::any(6)}, {std::any(3), std::any(7)}};
    const node* x_plus_y = call(&add, {p0, p1});
    const node* root = call(&sub, {x_plus_y, p1});
    const std::vector<int> labels = trace_outputs(root);
    const cut whole{.body = &model, .root = {.steps = {}}, .frontier = {}};
    ASSERT_TRUE(checker.check(p0, reader.read_seen_inputs(whole)));
    sut.replace_cut(whole, p0);
    EXPECT_EQ(bodies.get(model_id), p0);
    EXPECT_EQ(outputs_now(), labels);
}

TEST_F(CutReplacerIntegrationTest, ADroppedInputsSubtreeLeavesTheModel) {
    rows = {{std::any(1), std::any(5)}, {std::any(2), std::any(6)}};
    const node* zero = call(&mul, {p1, call(&sub, {p0, p0})});
    const node* root = call(&add, {p0, zero});
    const std::vector<int> labels = trace_outputs(root);
    const cut top_only{.body = &model, .root = {.steps = {}}, .frontier = {{.steps = {0}}, {.steps = {1}}}};
    const node* first_input = param(0);
    ASSERT_TRUE(checker.check(first_input, reader.read_seen_inputs(top_only)));
    sut.replace_cut(top_only, first_input);
    EXPECT_EQ(bodies.get(model_id), p0);
    EXPECT_EQ(outputs_now(), labels);
}

TEST_F(CutReplacerIntegrationTest, AConstantCanStartReadingAParamNothingReadBefore) {
    rows = {{std::any(2), std::any(0)}, {std::any(-2), std::any(0)}};
    const node* literal = call(&four, {});
    const node* root = call(&add, {literal, p1});
    const std::vector<int> labels = trace_outputs(root);
    const cut constant{.body = &model, .root = {.steps = {0}}, .frontier = {}};
    const node* square_of_first_argument = call(&mul, {param(0), param(0)});
    ASSERT_TRUE(checker.check(square_of_first_argument, reader.read_seen_inputs(constant)));
    sut.replace_cut(constant, square_of_first_argument);
    EXPECT_EQ(bodies.get(model_id), call(&add, {call(&mul, {p0, p0}), p1}));
    EXPECT_EQ(outputs_now(), labels);
}

TEST_F(CutReplacerIntegrationTest, AMixedCutWiresEdgesFirstThenArguments) {
    rows = {{std::any(3), std::any(4)}, {std::any(5), std::any(1)}};
    const node* product = call(&mul, {p0, p1});
    const node* root = call(&add, {product, p1});
    const std::vector<int> labels = trace_outputs(root);
    const cut mixed{.body = &model, .root = {.steps = {}}, .frontier = {{.steps = {0}}}};
    const node* candidate = call(&add, {param(2), param(0)});
    ASSERT_TRUE(checker.check(candidate, reader.read_seen_inputs(mixed)));
    sut.replace_cut(mixed, candidate);
    EXPECT_EQ(bodies.get(model_id), call(&add, {p1, product}));
    EXPECT_EQ(outputs_now(), labels);
}

TEST_F(CutReplacerIntegrationTest, AReplacementValidOnlyOnTheSeenRowsStillFitsTheData) {
    rows = {{std::any(0), std::any(0)}, {std::any(1), std::any(0)}};
    const node* square = call(&mul, {p0, p0});
    const node* root = call(&add, {square, p1});
    const std::vector<int> labels = trace_outputs(root);
    const cut squaring{.body = &model, .root = {.steps = {0}}, .frontier = {{.steps = {0, 0}}, {.steps = {0, 1}}}};
    ASSERT_TRUE(checker.check(param(0), reader.read_seen_inputs(squaring)));
    sut.replace_cut(squaring, param(0));
    EXPECT_EQ(bodies.get(model_id), call(&add, {p0, p1}));
    EXPECT_EQ(outputs_now(), labels);
}

TEST_F(CutReplacerIntegrationTest, OneOccurrenceOfASharedNodeIsReplacedAlone) {
    rows = {{std::any(2), std::any(2)}, {std::any(3), std::any(3)}};
    const node* root = call(&add, {call(&mul, {p0, p0}), call(&four, {})});
    const std::vector<int> labels = trace_outputs(root);
    const cut first_x{.body = &model, .root = {.steps = {0, 0}}, .frontier = {}};
    ASSERT_TRUE(checker.check(param(1), reader.read_seen_inputs(first_x)));
    sut.replace_cut(first_x, param(1));
    EXPECT_EQ(bodies.get(model_id), call(&add, {call(&mul, {p1, p0}), call(&four, {})}));
    EXPECT_EQ(outputs_now(), labels);
}

TEST_F(CutReplacerIntegrationTest, ACutCanSeverOneOccurrenceAndKeepTheOther) {
    rows = {{std::any(2), std::any(0)}, {std::any(3), std::any(0)}};
    const node* square = call(&mul, {p0, p0});
    const node* root = call(&add, {square, p1});
    const std::vector<int> labels = trace_outputs(root);
    const cut half{.body = &model, .root = {.steps = {0}}, .frontier = {{.steps = {0, 1}}}};
    const data_set seen = reader.read_seen_inputs(half);
    ASSERT_EQ(seen.inputs[0].size(), 3u);
    const node* candidate = call(&mul, {param(0), param(1)});
    ASSERT_TRUE(checker.check(candidate, seen));
    sut.replace_cut(half, candidate);
    EXPECT_EQ(bodies.get(model_id), root);
    EXPECT_EQ(outputs_now(), labels);
}

TEST_F(CutReplacerIntegrationTest, ReplacingACutInACalledBodyLeavesTheCallerAsItIs) {
    rows = {{std::any(0), std::any(1)}, {std::any(2), std::any(5)}};
    const node* helper_root = call(&add, {p0, p0});
    const body_id helper_id = bodies.insert(helper_root);
    const function_definition helper{
        .name = "helper",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = helper_id,
    };
    const node* root = call(&add, {call(&helper, {p0}), p1});
    const std::vector<int> labels = trace_outputs(root);
    const cut doubling{.body = &helper, .root = {.steps = {}}, .frontier = {}};
    const node* square = call(&mul, {param(0), param(0)});
    ASSERT_TRUE(checker.check(square, reader.read_seen_inputs(doubling)));
    sut.replace_cut(doubling, square);
    EXPECT_EQ(bodies.get(helper_id), square);
    EXPECT_EQ(bodies.get(model_id), root);
    EXPECT_EQ(outputs_now(), labels);
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatFailsTheCheckWouldChangeTheOutputs) {
    rows = {{std::any(1), std::any(5)}, {std::any(3), std::any(7)}};
    const node* square = call(&mul, {p0, p0});
    const node* root = call(&add, {square, p1});
    const std::vector<int> labels = trace_outputs(root);
    const cut squaring{.body = &model, .root = {.steps = {0}}, .frontier = {}};
    ASSERT_FALSE(checker.check(param(0), reader.read_seen_inputs(squaring)));
    sut.replace_cut(squaring, param(0));
    EXPECT_NE(outputs_now(), labels);
}
