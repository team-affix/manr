#include <cstddef>
#include <memory>
#include <stdexcept>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/plain_evaluator.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using bits_t = std::vector<bool>;
using definition_t = std::shared_ptr<const function_definition>;

struct MockRunPrimitive {
    MOCK_METHOD(bits_t, run_primitive, (const columns&));
};
struct MockReadBit {
    MOCK_METHOD(bool, read_bit, (const bit_column&, size_t), (const));
};

// Expressions over two inputs, on the row (true, false), with a primitive `nand` that a mock runs on one-row columns
// and counts, and a body that is evaluated inside, whose own callable must never be called. The bit reader reads each
// bit for real.
struct PlainEvaluatorTest : public ::testing::Test {
    NiceMock<MockReadBit> read_bit;
    plain_evaluator<NiceMock<MockReadBit>> sut{read_bit};
    MockRunPrimitive run_primitive;
    definition_t nand = std::make_shared<const function_definition>(function_definition{
        .name = "nand",
        .parameter_count = 2,
        .callable = [this](record& owner, size_t&, const columns& arguments) {
            ++owner.steps;
            return bit_column::pack(run_primitive.run_primitive(arguments));
        },
        .expression = nullptr});
    bits_t inputs{true, false};
    // The one-row column the primitive is handed for the row (`first`, `second`).
    static columns one_row(bool first, bool second) {
        return columns{.row_count = 1, .bits = {bit_column::pack({first}), bit_column::pack({second})}};
    }

    static bits_t apply_nand(const columns& arguments) {
        const bit_reader reader;
        bits_t given;
        for (size_t row = 0; row < arguments.row_count; ++row)
            given.push_back(!(reader.read_bit(arguments.bits[0], row) && reader.read_bit(arguments.bits[1], row)));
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
        ON_CALL(read_bit, read_bit(_, _)).WillByDefault([](const bit_column& column, size_t row) {
            return ((column.words[row / 64] >> (row % 64)) & 1) == 1;
        });
    }
};

}

TEST_F(PlainEvaluatorTest, AParamRootGivesItsArgumentsColumn) {
    const expression e{.parameter_count = 2, .roots = {1}, .nodes = {{1, param(1)}}};
    EXPECT_EQ(sut.evaluate(e, inputs), (bits_t{false}));
}

TEST_F(PlainEvaluatorTest, APrimitiveRunsOnAOneRowColumnOfItsChildrensBits) {
    const expression e{.parameter_count = 2,
                       .roots = {1},
                       .nodes = {{1, call(nand, {2, 3})}, {2, param(0)}, {3, param(1)}}};
    EXPECT_CALL(run_primitive, run_primitive(one_row(true, false)));
    EXPECT_EQ(sut.evaluate(e, inputs), (bits_t{true}));
}

TEST_F(PlainEvaluatorTest, EachRootGivesItsOwnBitInOrder) {
    const expression e{.parameter_count = 2,
                       .roots = {2, 1},
                       .nodes = {{1, call(nand, {2, 3})}, {2, param(0)}, {3, param(1)}}};
    EXPECT_EQ(sut.evaluate(e, inputs), (bits_t{true, true}));
}

TEST_F(PlainEvaluatorTest, ANodeReadByTwoParentsIsEvaluatedOnce) {
    // nand(n, n) where n = nand(x0, x1): not n, which is and(x0, x1), false on (true, false).
    const expression e{.parameter_count = 2,
                       .roots = {1},
                       .nodes = {{1, call(nand, {4, 4})}, {4, call(nand, {2, 3})}, {2, param(0)}, {3, param(1)}}};
    EXPECT_CALL(run_primitive, run_primitive(_)).Times(2);
    EXPECT_EQ(sut.evaluate(e, inputs), (bits_t{false}));
}

TEST_F(PlainEvaluatorTest, ACallOfABodyIsEvaluatedInsideOnItsChildrensBits) {
    // `swapped(a, b) = nand(b, a)`, called with its params swapped back: nand(x0, x1), through the body's syntax.
    const definition_t swapped = std::make_shared<const function_definition>(function_definition{
        .name = "swapped",
        .parameter_count = 2,
        .callable = [](record&, size_t&, const columns&) -> bit_column { throw std::logic_error("traced"); },
        .expression = std::make_shared<expression>(
            expression{.parameter_count = 2,
                       .roots = {1},
                       .nodes = {{1, call(nand, {3, 2})}, {2, param(0)}, {3, param(1)}}})});
    const expression e{.parameter_count = 2,
                       .roots = {1},
                       .nodes = {{1, call(swapped, {3, 2})}, {2, param(0)}, {3, param(1)}}};
    EXPECT_CALL(run_primitive, run_primitive(one_row(true, false))).WillOnce(Return(bits_t{true}));
    EXPECT_EQ(sut.evaluate(e, inputs), (bits_t{true}));
}

TEST_F(PlainEvaluatorTest, ANullaryPrimitiveIsHandedOneRow) {
    const definition_t truth = std::make_shared<const function_definition>(function_definition{
        .name = "true",
        .parameter_count = 0,
        .callable = [](record&, size_t&, const columns& arguments) {
            return bit_column::pack(bits_t(arguments.row_count, true));
        },
        .expression = nullptr});
    const expression e{.parameter_count = 2, .roots = {1}, .nodes = {{1, call(truth, {})}}};
    EXPECT_EQ(sut.evaluate(e, inputs), (bits_t{true}));
}
