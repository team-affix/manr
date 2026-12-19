#include <memory>
#include <string>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/dag_tracing_evaluator.hpp"
#include "value_objects/bit_column.hpp"

namespace {

// Each definition takes one step from the counter, charges it to its record and notes its name when run. Shared
// syntax e(x0, x1): 4 = and(3, 3), both slots reading 3 = not(1), 1 = param 0, and a second root 5 = not(4); param 1
// is read by nothing. `arguments` is four rows, each pair of bits once.
struct DagTracingEvaluatorTest : public ::testing::Test {
    dag_tracing_evaluator sut;

    std::vector<std::string> order;
    std::shared_ptr<const function_definition> make_definition(std::string name, size_t parameter_count,
                                                               function_definition::callable_t computed) {
        return std::make_shared<const function_definition>(function_definition{
            .name = name,
            .parameter_count = parameter_count,
            .callable =
                [this, name, computed](record& owner, size_t& remaining_steps, const columns& arguments) {
                    order.push_back(name);
                    remaining_steps -= 1;
                    owner.steps += 1;
                    return computed(owner, remaining_steps, arguments);
                },
            .expression = nullptr});
    }
    std::shared_ptr<const function_definition> conjunction =
        make_definition("and", 2, [](record&, size_t&, const columns& arguments) {
            const bit_reader reader;
            std::vector<bool> given(arguments.row_count);
            for (size_t row = 0; row < arguments.row_count; ++row)
                given[row] = reader.read_bit(arguments.bits[0], row) && reader.read_bit(arguments.bits[1], row);
            return bit_column::pack(given);
        });
    std::shared_ptr<const function_definition> negation =
        make_definition("not", 1, [](record&, size_t&, const columns& arguments) {
            const bit_reader reader;
            std::vector<bool> given(arguments.row_count);
            for (size_t row = 0; row < arguments.row_count; ++row)
                given[row] = !reader.read_bit(arguments.bits[0], row);
            return bit_column::pack(given);
        });
    std::shared_ptr<expression> evaluated = std::make_shared<expression>(
        expression{.parameter_count = 2, .roots = {4, 5}, .nodes = {}});
    columns arguments{.row_count = 4,
                      .bits = {bit_column::pack({false, true, false, true}),
                               bit_column::pack({false, false, true, true})}};

    void SetUp() override {
        evaluated->nodes.emplace(1, node{.content = node::param{.index = 0}});
        evaluated->nodes.emplace(3, node{.content = node::call{.definition = negation, .children = {1}}});
        evaluated->nodes.emplace(4, node{.content = node::call{.definition = conjunction, .children = {3, 3}}});
        evaluated->nodes.emplace(5, node{.content = node::call{.definition = negation, .children = {4}}});
    }
};

}

TEST_F(DagTracingEvaluatorTest, ANodeReadTwiceIsRunAndChargedOnce) {
    size_t remaining_steps = 10;
    const std::unique_ptr<evaluation> made = sut.evaluate(evaluated, arguments, remaining_steps);
    EXPECT_EQ(order, (std::vector<std::string>{"not", "and", "not"}));
    EXPECT_EQ(remaining_steps, 7u);
    EXPECT_EQ(made->records.at(3).steps, 1u);
}

TEST_F(DagTracingEvaluatorTest, EveryNodeUnderEveryRootGetsItsBitsOnEveryRow) {
    size_t remaining_steps = 10;
    const std::unique_ptr<evaluation> made = sut.evaluate(evaluated, arguments, remaining_steps);
    EXPECT_EQ(made->records.size(), 4u);
    EXPECT_EQ(made->records.at(1).outputs, bit_column::pack({false, true, false, true}));
    EXPECT_EQ(made->records.at(3).outputs, bit_column::pack({true, false, true, false}));
    EXPECT_EQ(made->records.at(4).outputs, bit_column::pack({true, false, true, false}));
    EXPECT_EQ(made->records.at(5).outputs, bit_column::pack({false, true, false, true}));
    EXPECT_EQ(made->records.at(1).steps, 0u);
}

TEST_F(DagTracingEvaluatorTest, TheEvaluationKeepsItsExpressionAndArguments) {
    size_t remaining_steps = 10;
    const std::unique_ptr<evaluation> made = sut.evaluate(evaluated, arguments, remaining_steps);
    EXPECT_EQ(made->expression, evaluated);
    EXPECT_EQ(made->arguments, arguments);
    EXPECT_TRUE(made->owners.empty());
}
