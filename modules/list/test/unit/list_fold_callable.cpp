#include <any>
#include <cstddef>
#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/list_fold_callable.hpp"
#include "value_objects/integer_list.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockApplyFunction {
    MOCK_METHOD(std::any, apply_function, (const function_value&, record&, size_t&, const std::vector<std::any>&),
                (const));
};

MATCHER_P2(IsIntegerPair, folded, element, "") {
    return arg.size() == 2 && std::any_cast<const integer&>(arg[0]) == folded &&
           std::any_cast<const integer&>(arg[1]) == element;
}

// The step is a function value; the applier answers each step with folded·10 + element, so the result spells out
// the order the elements were folded in.
struct ListFoldCallableTest : public ::testing::Test {
    NiceMock<MockApplyFunction> apply_function;
    list_fold_callable<NiceMock<MockApplyFunction>> sut{apply_function};
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    std::shared_ptr<const function_definition> definition = std::make_shared<const function_definition>(
        function_definition{.name = "step", .function_type = nullptr, .callable = {}, .expression = nullptr});
    std::any arguments[3] = {std::any(function_value{.definition = definition, .captured = {}}), std::any(),
                             std::any()};

    void SetUp() override {
        ON_CALL(apply_function, apply_function(_, _, _, _))
            .WillByDefault([](const function_value&, record&, size_t&, const std::vector<std::any>& stepped) {
                return std::any(integer(std::any_cast<const integer&>(stepped[0]) * 10 +
                                        std::any_cast<const integer&>(stepped[1])));
            });
    }
    std::any call(integer start, integer_list list) {
        arguments[1] = std::any(start);
        arguments[2] = std::any(list);
        return sut(owner, remaining_steps, arguments);
    }
};

}

TEST_F(ListFoldCallableTest, FoldsFromTheLeftStartingWithTheStart) {
    EXPECT_EQ(std::any_cast<integer>(call(integer(9), {integer(1), integer(2), integer(3)})), integer(9123));
}

TEST_F(ListFoldCallableTest, HandsEachStepTheValueSoFarThenTheElement) {
    InSequence in_order;
    EXPECT_CALL(apply_function, apply_function(_, _, _, IsIntegerPair(integer(0), integer(4))))
        .WillOnce(Return(std::any(integer(7))));
    EXPECT_CALL(apply_function, apply_function(_, _, _, IsIntegerPair(integer(7), integer(5))))
        .WillOnce(Return(std::any(integer(8))));
    EXPECT_EQ(std::any_cast<integer>(call(integer(0), {integer(4), integer(5)})), integer(8));
}

TEST_F(ListFoldCallableTest, AppliesTheStepItIsGivenOnTheRecordAndCounterItIsHanded) {
    arguments[1] = std::any(integer(0));
    arguments[2] = std::any(integer_list{integer(1)});
    EXPECT_CALL(apply_function, apply_function(Ref(std::any_cast<const function_value&>(arguments[0])), Ref(owner),
                                               Ref(remaining_steps), _))
        .WillOnce(Return(std::any(integer(0))));
    sut(owner, remaining_steps, arguments);
}

TEST_F(ListFoldCallableTest, FoldingTheEmptyListGivesTheStartWithoutApplyingTheStep) {
    EXPECT_CALL(apply_function, apply_function(_, _, _, _)).Times(0);
    EXPECT_EQ(std::any_cast<integer>(call(integer(6), {})), integer(6));
}
