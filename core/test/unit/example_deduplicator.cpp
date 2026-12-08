#include <any>
#include <string>
#include <typeindex>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/example_deduplicator.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockPrintValue {
    MOCK_METHOD(std::string, print_value, (const type*, const std::any&), (const));
};

// Inputs are ints or strings, printed as themselves. Outputs are ints and name each example.
struct ExampleDeduplicatorTest : public ::testing::Test {
    NiceMock<MockPrintValue> print_value;
    example_deduplicator<NiceMock<MockPrintValue>> sut{print_value};

    type int_type{.content = std::type_index(typeid(int))};
    type string_type{.content = std::type_index(typeid(std::string))};
    function_signature two_ints{.parameter_types = {&int_type, &int_type}, .return_type = &int_type};

    void SetUp() override {
        ON_CALL(print_value, print_value(_, _)).WillByDefault([this](const type* printed, const std::any& value) {
            if (printed == &string_type) return std::any_cast<std::string>(value);
            return std::to_string(std::any_cast<int>(value));
        });
    }
    static example make_example(std::vector<std::any> inputs, int output) {
        return example{.inputs = std::move(inputs), .output = std::any(output)};
    }
    static std::vector<int> outputs(const std::vector<example>& examples) {
        std::vector<int> found;
        for (const example& kept : examples)
            found.push_back(std::any_cast<int>(kept.output));
        return found;
    }
};

}

TEST_F(ExampleDeduplicatorTest, ExamplesWithDistinctInputsAreAllKeptInOrder) {
    const std::vector<example> kept = sut.deduplicate(
        two_ints, {make_example({1, 2}, 0), make_example({2, 1}, 1), make_example({1, 3}, 2)});
    EXPECT_EQ(outputs(kept), (std::vector<int>{0, 1, 2}));
}

TEST_F(ExampleDeduplicatorTest, AnExampleRepeatingEarlierInputsIsDroppedAndTheFirstKept) {
    const std::vector<example> kept = sut.deduplicate(
        two_ints, {make_example({1, 2}, 0), make_example({3, 4}, 1), make_example({1, 2}, 2)});
    EXPECT_EQ(outputs(kept), (std::vector<int>{0, 1}));
}

TEST_F(ExampleDeduplicatorTest, OutputsPlayNoPartInWhetherInputsRepeat) {
    const std::vector<example> kept = sut.deduplicate(two_ints, {make_example({1, 2}, 7), make_example({1, 2}, 8)});
    EXPECT_EQ(outputs(kept), (std::vector<int>{7}));
}

TEST_F(ExampleDeduplicatorTest, InputsWhosePrintsConcatenateEquallyAreStillDistinct) {
    const function_signature two_strings{.parameter_types = {&string_type, &string_type}, .return_type = &int_type};
    const std::vector<example> kept = sut.deduplicate(
        two_strings, {make_example({std::string("1"), std::string("23")}, 0),
                      make_example({std::string("12"), std::string("3")}, 1)});
    EXPECT_EQ(outputs(kept), (std::vector<int>{0, 1}));
}

TEST_F(ExampleDeduplicatorTest, EachInputIsPrintedByItsParametersType) {
    const function_signature mixed{.parameter_types = {&int_type, &string_type}, .return_type = &int_type};
    EXPECT_CALL(print_value, print_value(&int_type, _)).WillOnce(::testing::Return("1"));
    EXPECT_CALL(print_value, print_value(&string_type, _)).WillOnce(::testing::Return("a"));
    sut.deduplicate(mixed, {make_example({1, std::string("a")}, 0)});
}

TEST_F(ExampleDeduplicatorTest, ExamplesWithNoInputsAllRepeatTheFirst) {
    const function_signature nullary{.parameter_types = {}, .return_type = &int_type};
    const std::vector<example> kept = sut.deduplicate(nullary, {make_example({}, 4), make_example({}, 5)});
    EXPECT_EQ(outputs(kept), (std::vector<int>{4}));
}

TEST_F(ExampleDeduplicatorTest, NoExamplesGiveNone) {
    EXPECT_TRUE(sut.deduplicate(two_ints, {}).empty());
}
