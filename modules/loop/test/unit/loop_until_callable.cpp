#include <any>
#include <cstddef>
#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/loop_until_callable.hpp"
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

// The test `done` holds of states of at least 10; the step `step` doubles the state. Both are function values the
// applier answers by name.
struct LoopUntilCallableTest : public ::testing::Test {
    NiceMock<MockApplyFunction> apply_function;
    loop_until_callable<NiceMock<MockApplyFunction>> sut{apply_function};
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    std::shared_ptr<const function_definition> done = make_named("done");
    std::shared_ptr<const function_definition> step = make_named("step");
    std::any arguments[3] = {std::any(function_value{.definition = done, .captured = {}}),
                             std::any(function_value{.definition = step, .captured = {}}), std::any()};

    void SetUp() override {
        ON_CALL(apply_function, apply_function(_, _, _, _))
            .WillByDefault([this](const function_value& applied, record&, size_t&,
                                  const std::vector<std::any>& state) {
                const integer& value = std::any_cast<const integer&>(state[0]);
                if (applied.definition == done) return std::any(value >= 10);
                return std::any(integer(value * 2));
            });
    }
    std::any call(integer start) {
        arguments[2] = std::any(start);
        return sut(owner, remaining_steps, arguments);
    }
};

}

TEST_F(LoopUntilCallableTest, StepsTheStateUntilTheTestHolds) {
    EXPECT_EQ(std::any_cast<integer>(call(integer(3))), integer(12));
}

TEST_F(LoopUntilCallableTest, AStateTheTestHoldsOfIsReturnedUnstepped) {
    EXPECT_EQ(std::any_cast<integer>(call(integer(11))), integer(11));
}

TEST_F(LoopUntilCallableTest, TheFunctionsAreAppliedWithTheOwnerAndTheCounter) {
    EXPECT_CALL(apply_function, apply_function(_, Ref(owner), Ref(remaining_steps), _))
        .WillOnce(Return(std::any(false)))
        .WillOnce(Return(std::any(integer(20))))
        .WillOnce(Return(std::any(true)));
    EXPECT_EQ(std::any_cast<integer>(call(integer(10))), integer(20));
}
