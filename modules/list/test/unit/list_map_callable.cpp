#include <any>
#include <cstddef>
#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/list_map_callable.hpp"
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

MATCHER_P(IsOneInteger, expected, "") {
    return arg.size() == 1 && std::any_cast<const integer&>(arg[0]) == expected;
}

// The mapped function is a function value; the applier answers each element with ten times it.
struct ListMapCallableTest : public ::testing::Test {
    NiceMock<MockApplyFunction> apply_function;
    list_map_callable<NiceMock<MockApplyFunction>> sut{apply_function};
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    std::shared_ptr<const function_definition> definition = std::make_shared<const function_definition>(
        function_definition{.name = "f", .function_type = nullptr, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(apply_function, apply_function(_, _, _, _))
            .WillByDefault([](const function_value&, record&, size_t&, const std::vector<std::any>& arguments) {
                return std::any(integer(std::any_cast<const integer&>(arguments[0]) * 10));
            });
    }
    std::any arguments[2] = {std::any(function_value{.definition = definition, .captured = {}}), std::any()};

    integer_list call(integer_list list) {
        arguments[1] = std::any(list);
        return std::any_cast<integer_list>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(ListMapCallableTest, GivesTheFunctionsResultForEachElementInOrder) {
    EXPECT_EQ(call({integer(1), integer(2), integer(3)}), (integer_list{integer(10), integer(20), integer(30)}));
}

TEST_F(ListMapCallableTest, AppliesTheFunctionToEachElementAloneInOrder) {
    InSequence in_order;
    EXPECT_CALL(apply_function, apply_function(_, _, _, IsOneInteger(integer(4)))).WillOnce(Return(std::any(integer(0))));
    EXPECT_CALL(apply_function, apply_function(_, _, _, IsOneInteger(integer(5)))).WillOnce(Return(std::any(integer(0))));
    call({integer(4), integer(5)});
}

TEST_F(ListMapCallableTest, AppliesTheFunctionValueItIsGivenOnTheRecordAndCounterItIsHanded) {
    arguments[1] = std::any(integer_list{integer(1)});
    EXPECT_CALL(apply_function, apply_function(Ref(std::any_cast<const function_value&>(arguments[0])), Ref(owner),
                                               Ref(remaining_steps), _))
        .WillOnce(Return(std::any(integer(0))));
    sut(owner, remaining_steps, arguments);
}

TEST_F(ListMapCallableTest, MapsTheEmptyListToTheEmptyListWithoutApplyingTheFunction) {
    EXPECT_CALL(apply_function, apply_function(_, _, _, _)).Times(0);
    EXPECT_EQ(call({}), (integer_list{}));
}
