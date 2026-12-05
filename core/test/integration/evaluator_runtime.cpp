#include <any>
#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/context_input_row_table.hpp"
#include "infrastructure/function_pool.hpp"
#include "infrastructure/node_output_column_table.hpp"
#include "infrastructure/node_pool.hpp"
#include "runtime/evaluator_runtime.hpp"
#include "runtime/tracing_evaluator_runtime.hpp"

namespace {

// model(x, y) = add(sq(x), sq(y)), where sq is a body, sq(a) = mul(a, a).
struct EvaluatorRuntimeIntegrationTest : public ::testing::Test {
    node_pool nodes;
    function_pool bodies;
    context_input_row_table context_input_rows;
    node_output_column_table node_output_columns;
    evaluator_runtime sut{bodies};
    tracing_evaluator_runtime tracing{bodies, context_input_rows, node_output_columns};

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

    const node* a = nodes.intern(node{.content = node::param{.index = 0}});
    body_id sq_id = bodies.insert(nodes.intern(node{.content = node::call{.definition = &mul, .children = {a, a}}}));
    function_definition sq{
        .name = "sq",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = sq_id,
    };
    const node* y = nodes.intern(node{.content = node::param{.index = 1}});
    const node* root = nodes.intern(node{.content = node::call{.definition = &add, .children = {
        nodes.intern(node{.content = node::call{.definition = &sq, .children = {a}}}),
        nodes.intern(node{.content = node::call{.definition = &sq, .children = {y}}}),
    }}});
    body_id model = bodies.insert(root);
};

}

TEST_F(EvaluatorRuntimeIntegrationTest, ItGivesTheSameOutputsAsTracing) {
    for (const int value : {1, 2, 3}) {
        const std::vector<std::any> row{std::any(value), std::any(value + 10)};
        EXPECT_EQ(std::any_cast<int>(sut.evaluate(model, root, row)),
                  std::any_cast<int>(tracing.evaluate(model, root, row)));
    }
}

TEST_F(EvaluatorRuntimeIntegrationTest, NothingIsKeptBetweenEvaluations) {
    EXPECT_EQ(std::any_cast<int>(sut.evaluate(model, root, {std::any(1), std::any(2)})), 1 + 4);
    EXPECT_EQ(std::any_cast<int>(sut.evaluate(model, root, {std::any(3), std::any(4)})), 9 + 16);
}

TEST_F(EvaluatorRuntimeIntegrationTest, ItRecordsNothing) {
    sut.evaluate(model, root, {std::any(1), std::any(2)});
    EXPECT_THROW(context_input_rows.get_context_input_rows(model), std::out_of_range);
    EXPECT_THROW(node_output_columns.get_node_output_column(model, root), std::out_of_range);
}
