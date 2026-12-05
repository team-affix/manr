#include <any>
#include <functional>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/candidate_checker.hpp"
#include "infrastructure/cut_input_finder.hpp"
#include "infrastructure/context_input_row_table.hpp"
#include "infrastructure/function_pool.hpp"
#include "infrastructure/node_locator.hpp"
#include "infrastructure/node_output_column_table.hpp"
#include "infrastructure/node_pool.hpp"
#include "infrastructure/seen_input_reader.hpp"
#include "runtime/evaluator_runtime.hpp"
#include "runtime/tracing_evaluator_runtime.hpp"
#include "infrastructure/type_table.hpp"

namespace {

// model(x, y) = add(mul(x, x), 4), traced on three rows; candidates are checked against cuts of it.
struct CandidateCheckerIntegrationTest : public ::testing::Test {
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
    candidate_checker<evaluator_runtime, type_table> sut{checking, types};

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

    const node* p0 = nodes.intern(node{.content = node::param{.index = 0}});
    const node* p1 = nodes.intern(node{.content = node::param{.index = 1}});
    const node* literal = nodes.intern(node{.content = node::call{.definition = &four, .children = {}}});
    const node* square = nodes.intern(node{.content = node::call{.definition = &mul, .children = {p0, p0}}});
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
        types.insert(typeid(int), type{
            .equals = [](const std::any& left, const std::any& right) {
                return std::any_cast<int>(left) == std::any_cast<int>(right);
            },
            .hash = [](const std::any& value) { return std::hash<int>{}(std::any_cast<int>(value)); },
        });
        for (const int value : {1, 2, 3})
            tracing.evaluate(model_id, root, {std::any(value), std::any(10 * value)});
    }

    const node* call(const function_definition* definition, std::vector<const node*> children) {
        return nodes.intern(node{.content = node::call{.definition = definition, .children = children}});
    }
};

}

TEST_F(CandidateCheckerIntegrationTest, TheCutsOwnTermPasses) {
    const data_set seen = reader.read_seen_inputs(internal);
    EXPECT_TRUE(sut.check(call(&add, {p0, p1}), seen));
}

TEST_F(CandidateCheckerIntegrationTest, ATermThatDisagreesFails) {
    const data_set seen = reader.read_seen_inputs(internal);
    EXPECT_FALSE(sut.check(call(&mul, {p0, p1}), seen));
}

TEST_F(CandidateCheckerIntegrationTest, AWholeModelCutCanBeReplacedByAnEquivalentTermOverTheArguments) {
    const data_set seen = reader.read_seen_inputs(cut{.body = &model, .root = {.steps = {}}, .frontier = {}});
    const node* rewritten = call(&add, {literal, call(&mul, {p0, p0})});
    EXPECT_TRUE(sut.check(rewritten, seen));
}

TEST_F(CandidateCheckerIntegrationTest, AConstantCutCanBeReplacedByAnyTermAgreeingOnTheRowsItSaw) {
    const data_set seen = reader.read_seen_inputs(cut{.body = &model, .root = {.steps = {1}}, .frontier = {}});
    EXPECT_TRUE(sut.check(literal, seen));
    EXPECT_FALSE(sut.check(p0, seen));
}

TEST_F(CandidateCheckerIntegrationTest, ACheckAddsNoRowsToTheTrace) {
    const data_set seen = reader.read_seen_inputs(internal);
    sut.check(call(&add, {p0, p1}), seen);
    EXPECT_EQ(node_output_columns.get_node_output_column(model_id, root).size(), 3u);
    EXPECT_EQ(context_input_rows.get_context_input_rows(model_id).size(), 3u);
}
