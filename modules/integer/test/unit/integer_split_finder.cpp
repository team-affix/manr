#include <any>
#include <cstddef>
#include <memory>
#include <string>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/integer_split_finder.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using inputs_t = std::vector<std::vector<std::any>>;

struct MockMakeLiteral {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_literal, (const type*, std::any), (const));
};

// `less` is (integer, integer) → bool. Operands are banked terms, named calls with no children; the literal maker
// names each literal by its value.
struct IntegerSplitFinderTest : public ::testing::Test {
    NiceMock<MockMakeLiteral> make_literal;
    type integer_type{.content = std::type_index(typeid(integer))};
    type boolean_type{.content = std::type_index(typeid(bool))};
    type less_type{.content = function_signature{.parameter_types = {&integer_type, &integer_type},
                                                 .return_type = &boolean_type}};
    std::shared_ptr<const function_definition> less = std::make_shared<const function_definition>(
        function_definition{.name = "less", .function_type = &less_type, .callable = {}, .expression = nullptr});
    integer_split_finder<NiceMock<MockMakeLiteral>> sut{make_literal, &integer_type, less, 3};

    void SetUp() override {
        ON_CALL(make_literal, make_literal(_, _)).WillByDefault([](const type*, std::any value) {
            return make_named(std::any_cast<const integer&>(value).str());
        });
    }
    static std::shared_ptr<const function_definition> make_named(std::string name) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
    default_banked_term make_operand(std::string name, std::vector<int> values, size_t size) const {
        std::vector<std::any> held;
        for (const int value : values)
            held.push_back(std::any(integer(value)));
        return default_banked_term{
            .built = term{.content = term::call{.definition = make_named(std::move(name)), .children = {}}},
            .value_type = &integer_type,
            .values = std::move(held),
            .size = size};
    }
    // A split printed as `less(<operand>,<threshold>)`.
    static std::vector<std::string> print_splits(const std::vector<default_banked_term>& splits) {
        std::vector<std::string> printed;
        for (const default_banked_term& split : splits) {
            const term::call& call = std::get<term::call>(split.built.content);
            printed.push_back(call.definition->name + "(" +
                              std::get<term::call>(call.children[0].content).definition->name + "," +
                              std::get<term::call>(call.children[1].content).definition->name + ")");
        }
        return printed;
    }
};

}

TEST_F(IntegerSplitFinderTest, EveryDistinctValueButTheGreatestGivesAThresholdOneAboveItInOrder) {
    EXPECT_EQ(print_splits(sut.find_splits({make_operand("x", {3, 1, 3, 2}, 1)})),
              (std::vector<std::string>{"less(x,2)", "less(x,3)"}));
}

TEST_F(IntegerSplitFinderTest, ASplitGivesWhetherEachRowsValueIsBelowTheThreshold) {
    const std::vector<default_banked_term> splits = sut.find_splits({make_operand("x", {3, 1, 2}, 1)});
    ASSERT_EQ(splits.size(), 2u);
    std::vector<bool> below;
    for (const std::any& value : splits[1].values)
        below.push_back(std::any_cast<bool>(value));
    EXPECT_EQ(below, (std::vector<bool>{false, true, true}));
}

TEST_F(IntegerSplitFinderTest, ASplitIsOfLesssReturnTypeAndTwoLargerThanItsOperand) {
    const std::vector<default_banked_term> splits = sut.find_splits({make_operand("product", {1, 2}, 3)});
    ASSERT_EQ(splits.size(), 1u);
    EXPECT_EQ(splits[0].value_type, &boolean_type);
    EXPECT_EQ(splits[0].size, 5u);
    EXPECT_EQ(std::get<term::call>(splits[0].built.content).definition, less);
}

TEST_F(IntegerSplitFinderTest, TheThresholdIsALiteralOfTheIntegerType) {
    EXPECT_CALL(make_literal, make_literal(&integer_type, _)).WillOnce([](const type*, std::any value) {
        EXPECT_EQ(std::any_cast<const integer&>(value), integer(0));
        return make_named("0");
    });
    sut.find_splits({make_operand("x", {5, -1}, 1)});
}

TEST_F(IntegerSplitFinderTest, OneValueGivesNoSplit) {
    EXPECT_TRUE(sut.find_splits({make_operand("x", {4, 4, 4}, 1)}).empty());
}

TEST_F(IntegerSplitFinderTest, OnlyIntegerTermsAreSplitEachInTurn) {
    const default_banked_term flag{.built = term{.content = term::param{.index = 1}},
                           .value_type = &boolean_type,
                           .values = {std::any(true), std::any(false)},
                           .size = 1};
    EXPECT_EQ(print_splits(sut.find_splits({make_operand("x", {1, 2}, 1), flag, make_operand("y", {7, 8}, 1)})),
              (std::vector<std::string>{"less(x,2)", "less(y,8)"}));
}

TEST_F(IntegerSplitFinderTest, TheBankIsReadUpToTheFirstTermLargerThanTheMaxThresholdSize) {
    EXPECT_EQ(print_splits(sut.find_splits({make_operand("x", {1, 2}, 1), make_operand("large", {1, 2}, 4),
                                            make_operand("late", {1, 2}, 1)})),
              (std::vector<std::string>{"less(x,2)"}));
}
