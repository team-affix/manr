#include <any>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/evaluator.hpp"

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

namespace {

struct MockGetBodyRoot {
    MOCK_METHOD(const node*, get, (body_id), (const));
};

struct MockLogOutput {
    MOCK_METHOD(void, log_output, (body_id, const node*, const std::any&));
};

struct MockLogArguments {
    MOCK_METHOD(void, log_arguments, (body_id, const std::vector<std::any>&));
};

MATCHER_P(HoldsInt, expected, "") {
    return std::any_cast<int>(arg) == expected;
}

MATCHER_P2(HoldsInts, first, second, "") {
    return arg.size() == 2 && std::any_cast<int>(arg[0]) == first && std::any_cast<int>(arg[1]) == second;
}

MATCHER_P(HoldsOneInt, expected, "") {
    return arg.size() == 1 && std::any_cast<int>(arg[0]) == expected;
}

struct EvaluatorTest : public ::testing::Test {
    NiceMock<MockGetBodyRoot> get_body_root;
    NiceMock<MockLogOutput> log_output;
    NiceMock<MockLogArguments> log_arguments;
    evaluator<MockGetBodyRoot, MockLogOutput, MockLogArguments> sut{get_body_root, log_output, log_arguments};

    int square_calls = 0;
    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any* args) {
            return std::any(std::any_cast<int>(args[0]) + std::any_cast<int>(args[1]));
        }),
    };
    function_definition square{
        .name = "square",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([this](const std::any* args) {
            ++square_calls;
            const int value = std::any_cast<int>(args[0]);
            return std::any(value * value);
        }),
    };
    function_definition four{
        .name = "4",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any*) { return std::any(4); }),
    };
    function_definition square_body{
        .name = "square_body",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = body_id{1},
    };

    node x{.content = node::param{.index = 0}};
    node y{.content = node::param{.index = 1}};
    const std::vector<std::any> two_and_three{std::any(2), std::any(3)};
};

}

TEST_F(EvaluatorTest, AParamReadsTheArgumentAtItsIndex) {
    EXPECT_EQ(std::any_cast<int>(sut.evaluate(0, &y, two_and_three)), 3);
}

TEST_F(EvaluatorTest, APrimitiveRunsOnItsChildrensValues) {
    const node sum{.content = node::call{.definition = &add, .children = {&x, &y}}};
    EXPECT_EQ(std::any_cast<int>(sut.evaluate(0, &sum, two_and_three)), 5);
}

TEST_F(EvaluatorTest, ANullaryPrimitiveRunsWithNoArguments) {
    const node literal{.content = node::call{.definition = &four, .children = {}}};
    EXPECT_EQ(std::any_cast<int>(sut.evaluate(0, &literal, {})), 4);
}

TEST_F(EvaluatorTest, TheArgumentsAreLoggedOnceUnderTheBody) {
    StrictMock<MockLogArguments> strict_log_arguments;
    evaluator<MockGetBodyRoot, MockLogOutput, StrictMock<MockLogArguments>> strict{
        get_body_root, log_output, strict_log_arguments};
    EXPECT_CALL(strict_log_arguments, log_arguments(5, HoldsInts(2, 3))).Times(1);
    strict.evaluate(5, &x, two_and_three);
}

TEST_F(EvaluatorTest, EveryNodeIsLoggedUnderTheBodyAfterItsChildren) {
    StrictMock<MockLogOutput> strict_log_output;
    evaluator<MockGetBodyRoot, StrictMock<MockLogOutput>, MockLogArguments> strict{
        get_body_root, strict_log_output, log_arguments};
    const node sum{.content = node::call{.definition = &add, .children = {&x, &y}}};
    {
        InSequence in_order;
        EXPECT_CALL(strict_log_output, log_output(5, &x, HoldsInt(2)));
        EXPECT_CALL(strict_log_output, log_output(5, &y, HoldsInt(3)));
        EXPECT_CALL(strict_log_output, log_output(5, &sum, HoldsInt(5)));
    }
    strict.evaluate(5, &sum, two_and_three);
}

TEST_F(EvaluatorTest, ASharedNodeIsComputedAndLoggedOncePerActivation) {
    StrictMock<MockLogOutput> strict_log_output;
    evaluator<MockGetBodyRoot, StrictMock<MockLogOutput>, MockLogArguments> strict{
        get_body_root, strict_log_output, log_arguments};
    const node squared{.content = node::call{.definition = &square, .children = {&y}}};
    const node doubled{.content = node::call{.definition = &add, .children = {&squared, &squared}}};
    EXPECT_CALL(strict_log_output, log_output(0, &y, HoldsInt(3))).Times(1);
    EXPECT_CALL(strict_log_output, log_output(0, &squared, HoldsInt(9))).Times(1);
    EXPECT_CALL(strict_log_output, log_output(0, &doubled, HoldsInt(18))).Times(1);
    EXPECT_EQ(std::any_cast<int>(strict.evaluate(0, &doubled, two_and_three)), 18);
    EXPECT_EQ(square_calls, 1);
}

TEST_F(EvaluatorTest, ACallToABodyRunsTheRootThePoolHoldsOnTheChildrensValues) {
    const node squared{.content = node::call{.definition = &square, .children = {&x}}};
    const node call{.content = node::call{.definition = &square_body, .children = {&y}}};
    EXPECT_CALL(get_body_root, get(1)).WillOnce(Return(&squared));
    EXPECT_EQ(std::any_cast<int>(sut.evaluate(0, &call, two_and_three)), 9);
}

TEST_F(EvaluatorTest, ACallToABodyIsANewActivationLoggedUnderTheCallee) {
    StrictMock<MockLogOutput> strict_log_output;
    StrictMock<MockLogArguments> strict_log_arguments;
    evaluator<MockGetBodyRoot, StrictMock<MockLogOutput>, StrictMock<MockLogArguments>> strict{
        get_body_root, strict_log_output, strict_log_arguments};
    const node squared{.content = node::call{.definition = &square, .children = {&x}}};
    const node call{.content = node::call{.definition = &square_body, .children = {&y}}};
    ON_CALL(get_body_root, get(1)).WillByDefault(Return(&squared));
    {
        InSequence in_order;
        EXPECT_CALL(strict_log_arguments, log_arguments(0, HoldsInts(2, 3)));
        EXPECT_CALL(strict_log_output, log_output(0, &y, HoldsInt(3)));
        EXPECT_CALL(strict_log_arguments, log_arguments(1, HoldsOneInt(3)));
        EXPECT_CALL(strict_log_output, log_output(1, &x, HoldsInt(3)));
        EXPECT_CALL(strict_log_output, log_output(1, &squared, HoldsInt(9)));
        EXPECT_CALL(strict_log_output, log_output(0, &call, HoldsInt(9)));
    }
    strict.evaluate(0, &call, two_and_three);
}

TEST_F(EvaluatorTest, EachActivationOfABodyComputesItsOwnValues) {
    const node squared{.content = node::call{.definition = &square, .children = {&x}}};
    const node square_x{.content = node::call{.definition = &square_body, .children = {&x}}};
    const node square_y{.content = node::call{.definition = &square_body, .children = {&y}}};
    const node sum{.content = node::call{.definition = &add, .children = {&square_x, &square_y}}};
    ON_CALL(get_body_root, get(1)).WillByDefault(Return(&squared));
    EXPECT_CALL(log_output, log_output(_, _, _)).Times(AnyNumber());
    EXPECT_CALL(log_output, log_output(1, &squared, HoldsInt(4))).Times(1);
    EXPECT_CALL(log_output, log_output(1, &squared, HoldsInt(9))).Times(1);
    EXPECT_EQ(std::any_cast<int>(sut.evaluate(0, &sum, two_and_three)), 13);
    EXPECT_EQ(square_calls, 2);
}

TEST_F(EvaluatorTest, NothingIsKeptBetweenCallsToEvaluate) {
    const node squared{.content = node::call{.definition = &square, .children = {&x}}};
    EXPECT_EQ(std::any_cast<int>(sut.evaluate(0, &squared, {std::any(2)})), 4);
    EXPECT_EQ(std::any_cast<int>(sut.evaluate(0, &squared, {std::any(5)})), 25);
    EXPECT_EQ(square_calls, 2);
}

TEST_F(EvaluatorTest, EqualButDistinctNodesAreEachComputed) {
    const node first{.content = node::call{.definition = &square, .children = {&y}}};
    const node second{.content = node::call{.definition = &square, .children = {&y}}};
    const node sum{.content = node::call{.definition = &add, .children = {&first, &second}}};
    EXPECT_EQ(std::any_cast<int>(sut.evaluate(0, &sum, two_and_three)), 18);
    EXPECT_EQ(square_calls, 2);
}
