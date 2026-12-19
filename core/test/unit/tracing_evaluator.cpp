#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/tracing_evaluator.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

// Each definition takes one step from the counter and charges it to its record, and notes its name and the columns it
// was handed when run. e(x0, x1): 0 = and(1, 3), 1 = not(2), 2 = param 0, 3 = param 1. `arguments` is four rows, each
// pair of bits once, so every node's column differs from row to row.
struct TracingEvaluatorTest : public ::testing::Test {
    tracing_evaluator sut;
    bit_reader reader;

    std::vector<std::string> order;
    std::vector<columns> handed;
    std::shared_ptr<const function_definition> make_definition(std::string name, size_t parameter_count,
                                                               function_definition::callable_t computed) {
        return std::make_shared<const function_definition>(function_definition{
            .name = name,
            .parameter_count = parameter_count,
            .callable =
                [this, name, computed](record& owner, size_t& remaining_steps, const columns& arguments) {
                    order.push_back(name);
                    handed.push_back(arguments);
                    remaining_steps -= 1;
                    owner.steps += 1;
                    return computed(owner, remaining_steps, arguments);
                },
            .expression = nullptr});
    }
    std::shared_ptr<const function_definition> conjunction =
        make_definition("and", 2, [this](record&, size_t&, const columns& arguments) {
            std::vector<bool> given(arguments.row_count);
            for (size_t row = 0; row < arguments.row_count; ++row)
                given[row] = reader.read_bit(arguments.bits[0], row) && reader.read_bit(arguments.bits[1], row);
            return bit_column::pack(given);
        });
    std::shared_ptr<const function_definition> negation =
        make_definition("not", 1, [this](record&, size_t&, const columns& arguments) {
            std::vector<bool> given(arguments.row_count);
            for (size_t row = 0; row < arguments.row_count; ++row)
                given[row] = !reader.read_bit(arguments.bits[0], row);
            return bit_column::pack(given);
        });
    std::shared_ptr<const function_definition> disjunction =
        make_definition("or", 2, [this](record&, size_t&, const columns& arguments) {
            std::vector<bool> given(arguments.row_count);
            for (size_t row = 0; row < arguments.row_count; ++row)
                given[row] = reader.read_bit(arguments.bits[0], row) || reader.read_bit(arguments.bits[1], row);
            return bit_column::pack(given);
        });
    std::shared_ptr<const function_definition> truth =
        make_definition("true", 0, [](record&, size_t&, const columns& arguments) {
            return bit_column::fill(arguments.row_count, arguments.bits.empty());
        });
    std::shared_ptr<const expression> e = std::make_shared<const expression>(
        expression{.parameter_count = 2,
                   .roots = {0},
                   .nodes = {{0, node{.content = node::call{.definition = conjunction, .children = {1, 3}}}},
                             {1, node{.content = node::call{.definition = negation, .children = {2}}}},
                             {2, node{.content = node::param{.index = 0}}},
                             {3, node{.content = node::param{.index = 1}}}}});
    columns arguments{.row_count = 4, .bits = {bit_column::pack({false, false, true, true}),
                                               bit_column::pack({false, true, false, true})}};
    size_t remaining_steps = 10;

    std::unique_ptr<evaluation> evaluate_e() {
        return sut.evaluate(e, arguments, remaining_steps);
    }
};

}

TEST_F(TracingEvaluatorTest, TheRootsRecordHoldsTheExpressionsBitOnEveryRow) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    EXPECT_EQ(made->records.at(0).outputs, bit_column::pack({false, true, false, false}));
}

TEST_F(TracingEvaluatorTest, EveryNodeGetsARecordOfOneBitPerRow) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    ASSERT_EQ(made->records.size(), 4u);
    EXPECT_EQ(made->records.at(1).outputs, bit_column::pack({true, true, false, false}));
    EXPECT_EQ(made->records.at(2).outputs, bit_column::pack({false, false, true, true}));
    EXPECT_EQ(made->records.at(3).outputs, bit_column::pack({false, true, false, true}));
}

TEST_F(TracingEvaluatorTest, AParamsRecordIsItsArgumentsColumn) {
    const std::shared_ptr<const expression> swapped = std::make_shared<const expression>(
        expression{.parameter_count = 3,
                   .roots = {0},
                   .nodes = {{0, node{.content = node::call{.definition = conjunction, .children = {1, 2}}}},
                             {1, node{.content = node::param{.index = 2}}},
                             {2, node{.content = node::param{.index = 0}}}}});
    const columns three{.row_count = 3, .bits = {bit_column::pack({true, false, true}),
                                                 bit_column::pack({false, false, false}),
                                                 bit_column::pack({true, true, false})}};
    const std::unique_ptr<evaluation> made = sut.evaluate(swapped, three, remaining_steps);
    EXPECT_EQ(made->records.at(1).outputs, three.bits[2]);
    EXPECT_EQ(made->records.at(2).outputs, three.bits[0]);
    EXPECT_EQ(made->records.at(0).outputs, bit_column::pack({true, false, false}));
}

TEST_F(TracingEvaluatorTest, ACallIsHandedItsChildrensColumnsInOrderWithTheRowCount) {
    evaluate_e();
    ASSERT_EQ(handed.size(), 2u);
    EXPECT_EQ(handed[0], (columns{.row_count = 4, .bits = {bit_column::pack({false, false, true, true})}}));
    EXPECT_EQ(handed[1], (columns{.row_count = 4, .bits = {bit_column::pack({true, true, false, false}),
                                                           bit_column::pack({false, true, false, true})}}));
}

TEST_F(TracingEvaluatorTest, OneRowIsEvaluatedAlone) {
    const std::unique_ptr<evaluation> made =
        sut.evaluate(e, columns{.row_count = 1, .bits = {bit_column::pack({false}),
                                                         bit_column::pack({true})}}, remaining_steps);
    EXPECT_EQ(made->records.at(0).outputs, bit_column::pack({true}));
    EXPECT_EQ(made->records.at(1).outputs, bit_column::pack({true}));
}

TEST_F(TracingEvaluatorTest, EveryRootIsEvaluatedInOrder) {
    const std::shared_ptr<const expression> two_roots = std::make_shared<const expression>(
        expression{.parameter_count = 2,
                   .roots = {0, 4},
                   .nodes = {{0, node{.content = node::call{.definition = conjunction, .children = {1, 3}}}},
                             {1, node{.content = node::call{.definition = negation, .children = {2}}}},
                             {2, node{.content = node::param{.index = 0}}},
                             {3, node{.content = node::param{.index = 1}}},
                             {4, node{.content = node::call{.definition = negation, .children = {5}}}},
                             {5, node{.content = node::param{.index = 1}}}}});
    const std::unique_ptr<evaluation> made = sut.evaluate(two_roots, arguments, remaining_steps);
    ASSERT_EQ(made->records.size(), 6u);
    EXPECT_EQ(made->records.at(0).outputs, bit_column::pack({false, true, false, false}));
    EXPECT_EQ(made->records.at(4).outputs, bit_column::pack({true, false, true, false}));
    EXPECT_EQ(made->records.at(5).outputs, bit_column::pack({false, true, false, true}));
    EXPECT_EQ(order, (std::vector<std::string>{"not", "and", "not"}));
    EXPECT_EQ(remaining_steps, 7u);
}

TEST_F(TracingEvaluatorTest, TheEvaluationKeepsItsExpressionAndArguments) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    EXPECT_EQ(made->expression, e);
    EXPECT_EQ(made->arguments, arguments);
}

TEST_F(TracingEvaluatorTest, TheEvaluationKeepsItsExpressionAlive) {
    const std::weak_ptr<const expression> watched = e;
    const std::unique_ptr<evaluation> made = evaluate_e();
    e.reset();
    EXPECT_FALSE(watched.expired());
    EXPECT_EQ(made->expression->roots, (std::vector<node_id>{0}));
}

TEST_F(TracingEvaluatorTest, AParamTakesNoStepAndMakesNoEvaluation) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    EXPECT_EQ(made->records.at(2).steps, 0u);
    EXPECT_TRUE(made->records.at(2).evaluations.empty());
}

TEST_F(TracingEvaluatorTest, EachCallsRecordHoldsOnlyTheStepsChargedAtItPerRow) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    EXPECT_EQ(made->records.at(0).steps, 1u);
    EXPECT_EQ(made->records.at(1).steps, 1u);
}

TEST_F(TracingEvaluatorTest, TheCallsSpendTheCounterOncePerCallWhateverTheRowCount) {
    evaluate_e();
    EXPECT_EQ(remaining_steps, 8u);
}

TEST_F(TracingEvaluatorTest, ChildrenAreRunBeforeTheirCall) {
    evaluate_e();
    EXPECT_EQ(order, (std::vector<std::string>{"not", "and"}));
}

TEST_F(TracingEvaluatorTest, ChildrenAreRunLeftToRight) {
    const std::shared_ptr<const expression> both = std::make_shared<const expression>(
        expression{.parameter_count = 1,
                   .roots = {0},
                   .nodes = {{0, node{.content = node::call{.definition = conjunction, .children = {1, 3}}}},
                             {1, node{.content = node::call{.definition = negation, .children = {2}}}},
                             {2, node{.content = node::param{.index = 0}}},
                             {3, node{.content = node::call{.definition = disjunction, .children = {4, 5}}}},
                             {4, node{.content = node::param{.index = 0}}},
                             {5, node{.content = node::param{.index = 0}}}}});
    sut.evaluate(both, columns{.row_count = 2, .bits = {bit_column::pack({true, false})}}, remaining_steps);
    EXPECT_EQ(order, (std::vector<std::string>{"not", "or", "and"}));
}

TEST_F(TracingEvaluatorTest, ACallIsHandedItsOwnRecordWhichKeepsTheEvaluationsMadeThere) {
    const std::shared_ptr<const function_definition> nesting =
        make_definition("nesting", 0, [](record& owner, size_t&, const columns& arguments) {
            owner.evaluations.push_back(std::make_unique<evaluation>(
                evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}}));
            return bit_column::fill(arguments.row_count, false);
        });
    const std::shared_ptr<const expression> nested = std::make_shared<const expression>(expression{
        .parameter_count = 0,
        .roots = {0},
        .nodes = {{0, node{.content = node::call{.definition = negation, .children = {1}}}},
                  {1, node{.content = node::call{.definition = nesting, .children = {}}}}}});
    const std::unique_ptr<evaluation> made =
        sut.evaluate(nested, columns{.row_count = 2, .bits = {}}, remaining_steps);
    EXPECT_EQ(made->records.at(1).evaluations.size(), 1u);
    EXPECT_TRUE(made->records.at(0).evaluations.empty());
}

TEST_F(TracingEvaluatorTest, AHelperCallsEvaluationHasTheRowsItsCallableHandsIt) {
    // helper(x0) = not x0. The calling definition evaluates the helper on every row it is handed.
    const std::shared_ptr<const expression> helper = std::make_shared<const expression>(
        expression{.parameter_count = 1,
                   .roots = {0},
                   .nodes = {{0, node{.content = node::call{.definition = negation, .children = {1}}}},
                             {1, node{.content = node::param{.index = 0}}}}});
    const std::shared_ptr<const function_definition> calling =
        make_definition("helper", 1, [this, helper](record& owner, size_t& steps, const columns& values) {
            owner.evaluations.push_back(sut.evaluate(helper, values, steps));
            return owner.evaluations.back()->records.at(0).outputs;
        });
    const std::shared_ptr<const expression> caller = std::make_shared<const expression>(
        expression{.parameter_count = 2,
                   .roots = {0},
                   .nodes = {{0, node{.content = node::call{.definition = calling, .children = {1}}}},
                             {1, node{.content = node::param{.index = 1}}}}});
    const std::unique_ptr<evaluation> made = sut.evaluate(caller, arguments, remaining_steps);
    ASSERT_EQ(made->records.at(0).evaluations.size(), 1u);
    const evaluation& inner = *made->records.at(0).evaluations[0];
    EXPECT_EQ(inner.arguments, (columns{.row_count = 4, .bits = {bit_column::pack({false, true, false, true})}}));
    EXPECT_EQ(inner.records.at(0).outputs, bit_column::pack({true, false, true, false}));
    EXPECT_EQ(made->records.at(0).outputs, bit_column::pack({true, false, true, false}));
    EXPECT_EQ(made->owners, (std::set<node_id>{0}));
}

TEST_F(TracingEvaluatorTest, AHelperEvaluatedOnFewerRowsThanItsCallerKeepsItsOwnRowCount) {
    // The calling definition evaluates the helper on the last row alone and gives its bit on every row.
    const std::shared_ptr<const expression> helper = std::make_shared<const expression>(
        expression{.parameter_count = 1,
                   .roots = {0},
                   .nodes = {{0, node{.content = node::call{.definition = negation, .children = {1}}}},
                             {1, node{.content = node::param{.index = 0}}}}});
    const std::shared_ptr<const function_definition> calling =
        make_definition("helper", 1, [this, helper](record& owner, size_t& steps, const columns& values) {
            const columns last{.row_count = 1,
                               .bits = {bit_column::pack({reader.read_bit(values.bits[0], values.row_count - 1)})}};
            owner.evaluations.push_back(sut.evaluate(helper, last, steps));
            return bit_column::fill(values.row_count,
                                    reader.read_bit(owner.evaluations.back()->records.at(0).outputs, 0));
        });
    const std::shared_ptr<const expression> caller = std::make_shared<const expression>(
        expression{.parameter_count = 2,
                   .roots = {0},
                   .nodes = {{0, node{.content = node::call{.definition = calling, .children = {1}}}},
                             {1, node{.content = node::param{.index = 0}}}}});
    const std::unique_ptr<evaluation> made = sut.evaluate(caller, arguments, remaining_steps);
    const evaluation& inner = *made->records.at(0).evaluations[0];
    EXPECT_EQ(inner.arguments.row_count, 1u);
    EXPECT_EQ(inner.records.at(1).outputs, bit_column::pack({true}));
    EXPECT_EQ(inner.records.at(0).outputs, bit_column::pack({false}));
    EXPECT_EQ(made->records.at(0).outputs, bit_column::pack({false, false, false, false}));
}

TEST_F(TracingEvaluatorTest, TheOwnersAreExactlyTheNodesWhoseRecordsKeepEvaluations) {
    const std::shared_ptr<const function_definition> nesting =
        make_definition("nesting", 0, [](record& owner, size_t&, const columns& values) {
            owner.evaluations.push_back(std::make_unique<evaluation>(
                evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}}));
            return bit_column::fill(values.row_count, false);
        });
    const std::shared_ptr<const expression> nested = std::make_shared<const expression>(expression{
        .parameter_count = 1,
        .roots = {0},
        .nodes = {{0, node{.content = node::call{.definition = conjunction, .children = {1, 3}}}},
                  {1, node{.content = node::call{.definition = negation, .children = {2}}}},
                  {2, node{.content = node::call{.definition = nesting, .children = {}}}},
                  {3, node{.content = node::param{.index = 0}}}}});
    const std::unique_ptr<evaluation> made =
        sut.evaluate(nested, columns{.row_count = 2, .bits = {bit_column::pack({true, false})}}, remaining_steps);
    EXPECT_EQ(made->owners, (std::set<node_id>{2}));
}

TEST_F(TracingEvaluatorTest, AnEvaluationWhereNoCallMakesAnEvaluationHasNoOwners) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    EXPECT_TRUE(made->owners.empty());
}

TEST_F(TracingEvaluatorTest, ACallWithNoChildrenRunsOnNoColumnsButEveryRow) {
    const std::shared_ptr<const expression> constant = std::make_shared<const expression>(
        expression{.parameter_count = 0,
                   .roots = {0},
                   .nodes = {{0, node{.content = node::call{.definition = truth, .children = {}}}}}});
    const std::unique_ptr<evaluation> made =
        sut.evaluate(constant, columns{.row_count = 3, .bits = {}}, remaining_steps);
    EXPECT_EQ(made->records.at(0).outputs, bit_column::pack({true, true, true}));
    EXPECT_EQ(handed, (std::vector<columns>{columns{.row_count = 3, .bits = {}}}));
}

TEST_F(TracingEvaluatorTest, ACallWithNoChildrenInsideAnExpressionWithParametersRunsOnEveryRow) {
    const std::shared_ptr<const expression> mixed = std::make_shared<const expression>(
        expression{.parameter_count = 2,
                   .roots = {0},
                   .nodes = {{0, node{.content = node::call{.definition = conjunction, .children = {1, 2}}}},
                             {1, node{.content = node::call{.definition = truth, .children = {}}}},
                             {2, node{.content = node::param{.index = 1}}}}});
    const std::unique_ptr<evaluation> made = sut.evaluate(mixed, arguments, remaining_steps);
    EXPECT_EQ(made->records.at(1).outputs, bit_column::pack({true, true, true, true}));
    EXPECT_EQ(made->records.at(0).outputs, bit_column::pack({false, true, false, true}));
}

TEST_F(TracingEvaluatorTest, AnExpressionOnNoRowsGivesEmptyColumns) {
    const std::unique_ptr<evaluation> made =
        sut.evaluate(e, columns{.row_count = 0, .bits = {bit_column::pack({}), bit_column::pack({})}}, remaining_steps);
    EXPECT_EQ(made->records.at(0).outputs, bit_column::pack({}));
    EXPECT_EQ(made->records.at(2).outputs, bit_column::pack({}));
    EXPECT_EQ(remaining_steps, 8u);
}

TEST_F(TracingEvaluatorTest, AFailingCallAbandonsTheEvaluation) {
    const std::shared_ptr<const function_definition> failing =
        make_definition("failing", 0, [](record&, size_t&, const columns&) -> bit_column {
            throw evaluation_failure{.reason = evaluation_failure::reason_t::size_limit_exceeded};
        });
    const std::shared_ptr<const expression> failed = std::make_shared<const expression>(expression{
        .parameter_count = 0,
        .roots = {0},
        .nodes = {{0, node{.content = node::call{.definition = negation, .children = {1}}}},
                  {1, node{.content = node::call{.definition = failing, .children = {}}}}}});
    EXPECT_THROW(sut.evaluate(failed, columns{.row_count = 2, .bits = {}}, remaining_steps), evaluation_failure);
    EXPECT_EQ(order, (std::vector<std::string>{"failing"}));
}

TEST_F(TracingEvaluatorTest, ACallableGivingTheWrongNumberOfBitsThrowsInDebug) {
    const std::shared_ptr<const function_definition> short_of_rows =
        make_definition("short", 0, [](record&, size_t&, const columns&) { return bit_column::pack({true}); });
    const std::shared_ptr<const expression> shorted = std::make_shared<const expression>(
        expression{.parameter_count = 0,
                   .roots = {0},
                   .nodes = {{0, node{.content = node::call{.definition = short_of_rows, .children = {}}}}}});
    EXPECT_THROW(sut.evaluate(shorted, columns{.row_count = 3, .bits = {}}, remaining_steps), std::logic_error);
}

TEST_F(TracingEvaluatorTest, AnArgumentColumnOfTheWrongLengthThrowsInDebug) {
    EXPECT_THROW(sut.evaluate(e, columns{.row_count = 4, .bits = {bit_column::pack({false, true}),
                                                                  bit_column::pack({false, true, false, true})}},
                              remaining_steps),
                 std::logic_error);
}

TEST_F(TracingEvaluatorTest, ArgumentsOtherThanOneColumnPerParameterThrowInDebug) {
    EXPECT_THROW(sut.evaluate(e, columns{.row_count = 2, .bits = {bit_column::pack({false, true})}}, remaining_steps),
                 std::logic_error);
}
