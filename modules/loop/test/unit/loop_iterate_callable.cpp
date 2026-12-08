#include <any>
#include <cstddef>
#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/loop_iterate_callable.hpp"
#include "value_objects/integer.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockApplyFunction {
    MOCK_METHOD(std::any, apply_function, (const function_value&, record&, size_t&, const std::vector<std::any>&),
                (const));
};

std::shared_ptr<const function_definition> make_named(const char* name) {
    return std::make_shared<const function_definition>(
        function_definition{.name = name, .function_type = nullptr, .callable = {}, .expression = nullptr});
}

// The step `step` doubles the state; it is a function value the applier answers.
struct LoopIterateCallableTest : public ::testing::Test {
    NiceMock<MockApplyFunction> apply_function;
    loop_iterate_callable<NiceMock<MockApplyFunction>> sut{apply_function};
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    std::shared_ptr<const function_definition> step = make_named("step");
    std::any arguments[3] = {std::any(), std::any(function_value{.definition = step, .captured = {}}), std::any()};

    void SetUp() override {
        ON_CALL(apply_function, apply_function(_, _, _, _))
            .WillByDefault([](const function_value&, record&, size_t&, const std::vector<std::any>& state) {
                return std::any(integer(std::any_cast<const integer&>(state[0]) * 2));
            });
    }
    std::any call(integer count, integer start) {
        arguments[0] = std::any(count);
        arguments[2] = std::any(start);
        return sut(owner, remaining_steps, arguments);
    }
};

}

TEST_F(LoopIterateCallableTest, AppliesTheStepCountTimes) {
    EXPECT_EQ(std::any_cast<integer>(call(integer(3), integer(5))), integer(40));
}

TEST_F(LoopIterateCallableTest, ANonPositiveCountLeavesTheStateAsItIs) {
    EXPECT_CALL(apply_function, apply_function(_, _, _, _)).Times(0);
    EXPECT_EQ(std::any_cast<integer>(call(integer(-2), integer(5))), integer(5));
}

TEST_F(LoopIterateCallableTest, TheStepIsAppliedWithTheOwnerAndTheCounter) {
    EXPECT_CALL(apply_function, apply_function(_, Ref(owner), Ref(remaining_steps), _))
        .WillOnce(Return(std::any(integer(1))));
    call(integer(1), integer(5));
}
