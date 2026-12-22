#include <map>
#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/expression_column_evaluator.hpp"
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/function_definition.hpp"

namespace {

// `and` and `not` as primitives on whole columns, and a body `nand` calling them.
struct ExpressionColumnEvaluatorTest : public ::testing::Test {
    expression_column_evaluator sut;
    std::shared_ptr<const function_definition> and_definition =
        std::make_shared<const function_definition>(function_definition{
            .name = "and",
            .parameter_count = 2,
            .callable = [](record&, size_t&, const columns& arguments) {
                bit_column given = arguments.bits[0];
                for (size_t word = 0; word < given.words.size(); ++word)
                    given.words[word] &= arguments.bits[1].words[word];
                return given;
            },
            .expression = nullptr});
    std::shared_ptr<const function_definition> not_definition =
        std::make_shared<const function_definition>(function_definition{
            .name = "not",
            .parameter_count = 1,
            .callable = [](record&, size_t&, const columns& arguments) {
                std::vector<bool> bits;
                for (size_t row = 0; row < arguments.row_count; ++row)
                    bits.push_back(((arguments.bits[0].words[row / 64] >> (row % 64)) & 1) == 0);
                return bit_column::pack(bits);
            },
            .expression = nullptr});

    static node make_param(size_t index) {
        return node{.content = node::param{.index = index}};
    }
    static node make_call(const std::shared_ptr<const function_definition>& definition,
                          std::vector<node_id> children) {
        return node{.content = node::call{.definition = definition, .children = std::move(children)}};
    }
};

}

TEST_F(ExpressionColumnEvaluatorTest, GivesTheColumnOfEveryNodeTheRootsReach) {
    // 3 = not(and(x0, x1)); node 4, unreached, is left out.
    const expression e{.parameter_count = 2,
                       .roots = {3},
                       .nodes = {{0, make_param(0)},
                                 {1, make_param(1)},
                                 {2, make_call(and_definition, {0, 1})},
                                 {3, make_call(not_definition, {2})},
                                 {4, make_call(not_definition, {0})}}};
    const std::map<node_id, bit_column> evaluated = sut.evaluate_columns(
        e, {bit_column::pack({true, true, false, false}), bit_column::pack({true, false, true, false})});
    EXPECT_EQ(evaluated.size(), 4u);
    EXPECT_EQ(evaluated.at(2), bit_column::pack({true, false, false, false}));
    EXPECT_EQ(evaluated.at(3), bit_column::pack({false, true, true, true}));
    EXPECT_EQ(evaluated.at(0), bit_column::pack({true, true, false, false}));
}

TEST_F(ExpressionColumnEvaluatorTest, EvaluatesACallOfABodyOnItsChildrensColumns) {
    const std::shared_ptr<expression> body = std::make_shared<expression>(
        expression{.parameter_count = 2,
                   .roots = {2},
                   .nodes = {{0, make_param(0)}, {1, make_param(1)}, {2, make_call(and_definition, {0, 1})}}});
    const std::shared_ptr<const function_definition> both = std::make_shared<const function_definition>(
        function_definition{.name = "both", .parameter_count = 2, .callable = {}, .expression = body});
    // 3 = both(not(x0), x1)
    const expression e{.parameter_count = 2,
                       .roots = {3},
                       .nodes = {{0, make_param(0)},
                                 {1, make_param(1)},
                                 {2, make_call(not_definition, {0})},
                                 {3, make_call(both, {2, 1})}}};
    const std::map<node_id, bit_column> evaluated = sut.evaluate_columns(
        e, {bit_column::pack({true, true, false, false}), bit_column::pack({true, false, true, false})});
    EXPECT_EQ(evaluated.at(3), bit_column::pack({false, false, true, false}));
}

TEST_F(ExpressionColumnEvaluatorTest, GivesARootOnEveryRowAcrossWordBoundaries) {
    std::vector<bool> left;
    std::vector<bool> right;
    std::vector<bool> expected;
    for (size_t row = 0; row < 150; ++row) {
        left.push_back(row % 3 == 0);
        right.push_back(row % 5 != 0);
        expected.push_back(!(left.back() && right.back()));
    }
    const expression e{.parameter_count = 2,
                       .roots = {3},
                       .nodes = {{0, make_param(0)},
                                 {1, make_param(1)},
                                 {2, make_call(and_definition, {0, 1})},
                                 {3, make_call(not_definition, {2})}}};
    EXPECT_EQ(sut.evaluate_columns(e, {bit_column::pack(left), bit_column::pack(right)}).at(3),
              bit_column::pack(expected));
}
