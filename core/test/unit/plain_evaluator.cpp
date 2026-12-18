#include <cstddef>
#include <memory>
#include <stdexcept>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/plain_evaluator.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"

namespace {

using ::testing::_;
using ::testing::Return;
using bits_t = std::vector<bool>;
using definition_t = std::shared_ptr<const function_definition>;

struct MockRunPrimitive {
    MOCK_METHOD(bits_t, run_primitive, (const columns&));
};

// Expressions over two inputs, with a primitive `nand` that a mock runs and counts, and a body that is evaluated
// inside, whose own callable must never be called.
struct PlainEvaluatorTest : public ::testing::Test {
    plain_evaluator sut;
    MockRunPrimitive run_primitive;
    definition_t nand = std::make_shared<const function_definition>(function_definition{
        .name = "nand",
        .parameter_count = 2,
        .callable = [this](record& owner, size_t&, const columns& arguments) {
            ++owner.steps;
            return run_primitive.run_primitive(arguments);
        },
        .expression = nullptr});
    columns inputs{.row_count = 4, .bits = {{false, true, false, true}, {false, false, true, true}}};

    static bits_t apply_nand(const columns& arguments) {
        bits_t given;
        for (size_t row = 0; row < arguments.row_count; ++row)
            given.push_back(!(arguments.bits[0][row] && arguments.bits[1][row]));
        return given;
    }
    static node param(size_t index) { return node{.content = node::param{.index = index}}; }
    static node call(definition_t definition, std::vector<node_id> children) {
        return node{.content = node::call{.definition = std::move(definition), .children = std::move(children)}};
    }

    void SetUp() override {
        ON_CALL(run_primitive, run_primitive(_)).WillByDefault([](const columns& arguments) {
            return apply_nand(arguments);
        });
    }
};

}

TEST_F(PlainEvaluatorTest, AParamRootGivesItsArgumentsColumn) {
    const expression e{.parameter_count = 2, .roots = {1}, .nodes = {{1, param(1)}}};
    EXPECT_EQ(sut.evaluate(e, inputs), (std::vector<bits_t>{{false, false, true, true}}));
}

TEST_F(PlainEvaluatorTest, APrimitiveRunsOnItsChildrensColumns) {
    const expression e{.parameter_count = 2,
                       .roots = {1},
                       .nodes = {{1, call(nand, {2, 3})}, {2, param(0)}, {3, param(1)}}};
    EXPECT_CALL(run_primitive, run_primitive(inputs));
    EXPECT_EQ(sut.evaluate(e, inputs), (std::vector<bits_t>{{true, true, true, false}}));
}

TEST_F(PlainEvaluatorTest, EachRootGivesItsOwnColumnInOrder) {
    const expression e{.parameter_count = 2,
                       .roots = {2, 1},
                       .nodes = {{1, call(nand, {2, 3})}, {2, param(0)}, {3, param(1)}}};
    EXPECT_EQ(sut.evaluate(e, inputs),
              (std::vector<bits_t>{{false, true, false, true}, {true, true, true, false}}));
}

TEST_F(PlainEvaluatorTest, ANodeReadByTwoParentsIsEvaluatedOnce) {
    // nand(n, n) where n = nand(x0, x1): not n, which is and(x0, x1).
    const expression e{.parameter_count = 2,
                       .roots = {1},
                       .nodes = {{1, call(nand, {4, 4})}, {4, call(nand, {2, 3})}, {2, param(0)}, {3, param(1)}}};
    EXPECT_CALL(run_primitive, run_primitive(_)).Times(2);
    EXPECT_EQ(sut.evaluate(e, inputs), (std::vector<bits_t>{{false, false, false, true}}));
}

TEST_F(PlainEvaluatorTest, ACallOfABodyIsEvaluatedInsideOnItsChildrensColumns) {
    // `swapped(a, b) = nand(b, a)`, called with its params swapped back: nand(x0, x1), through the body's syntax.
    const definition_t swapped = std::make_shared<const function_definition>(function_definition{
        .name = "swapped",
        .parameter_count = 2,
        .callable = [](record&, size_t&, const columns&) -> bits_t { throw std::logic_error("traced"); },
        .expression = std::make_shared<expression>(
            expression{.parameter_count = 2,
                       .roots = {1},
                       .nodes = {{1, call(nand, {3, 2})}, {2, param(0)}, {3, param(1)}}})});
    const expression e{.parameter_count = 2,
                       .roots = {1},
                       .nodes = {{1, call(swapped, {3, 2})}, {2, param(0)}, {3, param(1)}}};
    EXPECT_CALL(run_primitive, run_primitive(inputs)).WillOnce(Return(apply_nand(inputs)));
    EXPECT_EQ(sut.evaluate(e, inputs), (std::vector<bits_t>{{true, true, true, false}}));
}

TEST_F(PlainEvaluatorTest, ANullaryPrimitiveIsHandedTheRowCount) {
    const definition_t truth = std::make_shared<const function_definition>(function_definition{
        .name = "true",
        .parameter_count = 0,
        .callable = [](record&, size_t&, const columns& arguments) { return bits_t(arguments.row_count, true); },
        .expression = nullptr});
    const expression e{.parameter_count = 2, .roots = {1}, .nodes = {{1, call(truth, {})}}};
    EXPECT_EQ(sut.evaluate(e, inputs), (std::vector<bits_t>{{true, true, true, true}}));
}
