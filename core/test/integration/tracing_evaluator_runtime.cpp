#include <any>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/context_input_row_table.hpp"
#include "infrastructure/function_pool.hpp"
#include "infrastructure/node_output_column_table.hpp"
#include "infrastructure/node_pool.hpp"
#include "runtime/tracing_evaluator_runtime.hpp"

namespace {

// model(x, y) = add(add(sq(x), sq(y)), sq(x)), where sq is a body, sq(a) = mul(a, a); the two sq(x) intern to one node.
struct TracingEvaluatorRuntimeIntegrationTest : public ::testing::Test {
    node_pool nodes;
    function_pool bodies;
    context_input_row_table context_input_rows;
    node_output_column_table node_output_columns;
    tracing_evaluator_runtime sut{bodies, context_input_rows, node_output_columns};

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
    const node* product = nodes.intern(node{.content = node::call{.definition = &mul, .children = {a, a}}});
    body_id sq_id = bodies.insert(product);
    function_definition sq{
        .name = "sq",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = sq_id,
    };

    const node* x = nodes.intern(node{.content = node::param{.index = 0}});
    const node* y = nodes.intern(node{.content = node::param{.index = 1}});
    const node* sq_x = nodes.intern(node{.content = node::call{.definition = &sq, .children = {x}}});
    const node* sq_y = nodes.intern(node{.content = node::call{.definition = &sq, .children = {y}}});
    const node* sum = nodes.intern(node{.content = node::call{.definition = &add, .children = {sq_x, sq_y}}});
    const node* sq_x_again = nodes.intern(node{.content = node::call{.definition = &sq, .children = {x}}});
    const node* root = nodes.intern(node{.content = node::call{.definition = &add, .children = {sum, sq_x_again}}});
    body_id model = bodies.insert(root);

    const std::vector<std::vector<std::any>> rows{
        {std::any(1), std::any(2)},
        {std::any(3), std::any(4)},
        {std::any(5), std::any(6)},
    };

    void evaluate_all() {
        for (const std::vector<std::any>& row : rows)
            sut.evaluate(model, bodies.get(model), row);
    }
};

}

TEST_F(TracingEvaluatorRuntimeIntegrationTest, TheModelComputesItsValueOnEveryRow) {
    EXPECT_EQ(std::any_cast<int>(sut.evaluate(model, bodies.get(model), rows[1])), 9 + 16 + 9);
}

TEST_F(TracingEvaluatorRuntimeIntegrationTest, EveryColumnOfTheModelHasOneRowPerActivation) {
    evaluate_all();
    for (const node* e : {x, y, sq_x, sq_y, sum, root})
        EXPECT_EQ(node_output_columns.get_node_output_column(model, e).size(), rows.size());
    EXPECT_EQ(context_input_rows.get_context_input_rows(model).size(), rows.size());
}

TEST_F(TracingEvaluatorRuntimeIntegrationTest, AnInternedRepeatIsOneNodeWithOneRowPerActivation) {
    evaluate_all();
    EXPECT_EQ(sq_x, sq_x_again);
    EXPECT_EQ(node_output_columns.get_node_output_column(model, sq_x).size(), rows.size());
}

TEST_F(TracingEvaluatorRuntimeIntegrationTest, ACalledBodyHasOneRowPerCallAndItsColumnsLineUp) {
    evaluate_all();
    const size_t calls = 2 * rows.size();
    EXPECT_EQ(context_input_rows.get_context_input_rows(sq_id).size(), calls);
    EXPECT_EQ(node_output_columns.get_node_output_column(sq_id, a).size(), calls);
    EXPECT_EQ(node_output_columns.get_node_output_column(sq_id, product).size(), calls);
    for (size_t row = 0; row < calls; ++row) {
        const int argument = std::any_cast<int>(context_input_rows.get_context_input_rows(sq_id)[row][0]);
        EXPECT_EQ(std::any_cast<int>(node_output_columns.get_node_output_column(sq_id, a)[row]), argument);
        EXPECT_EQ(std::any_cast<int>(node_output_columns.get_node_output_column(sq_id, product)[row]),
                  argument * argument);
    }
}

TEST_F(TracingEvaluatorRuntimeIntegrationTest, TheModelsArgumentRowsAreTheData) {
    evaluate_all();
    const std::vector<std::vector<std::any>>& recorded = context_input_rows.get_context_input_rows(model);
    for (size_t row = 0; row < rows.size(); ++row) {
        EXPECT_EQ(std::any_cast<int>(recorded[row][0]), std::any_cast<int>(rows[row][0]));
        EXPECT_EQ(std::any_cast<int>(recorded[row][1]), std::any_cast<int>(rows[row][1]));
    }
}

TEST_F(TracingEvaluatorRuntimeIntegrationTest, AParamNodeSharedAcrossBodiesHasAColumnInEach) {
    evaluate_all();
    EXPECT_EQ(x, a);
    EXPECT_EQ(node_output_columns.get_node_output_column(model, x).size(), rows.size());
    EXPECT_EQ(node_output_columns.get_node_output_column(sq_id, a).size(), 2 * rows.size());
}
