#include <any>
#include <cstddef>
#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/integer_digits_callable.hpp"
#include "value_objects/integer.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;

struct MockApplyFunction {
    MOCK_METHOD(std::any, apply_function, (const function_value&, record&, size_t&, const std::vector<std::any>&),
                (const));
};

// The applier answers each step with folded·100 + digit, so the result spells out the order of the steps.
struct IntegerDigitsCallableTest : public ::testing::Test {
    NiceMock<MockApplyFunction> apply_function;
    integer_digits_callable<NiceMock<MockApplyFunction>> sut{apply_function, integer(10)};
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    std::shared_ptr<const function_definition> definition = std::make_shared<const function_definition>(
        function_definition{.name = "step", .function_type = nullptr, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(apply_function, apply_function(_, _, _, _))
            .WillByDefault([](const function_value&, record&, size_t&, const std::vector<std::any>& stepped) {
                return std::any(integer(std::any_cast<const integer&>(stepped[1]) * 100 +
                                        std::any_cast<const integer&>(stepped[0])));
            });
    }
    integer call(integer base, std::any folded) {
        const std::any arguments[] = {std::any(function_value{.definition = definition, .captured = {}}),
                                      std::any(base), std::move(folded)};
        return std::any_cast<integer>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(IntegerDigitsCallableTest, ZeroGivesTheBase) {
    EXPECT_EQ(call(integer(7), std::any(integer(0))), integer(7));
}

TEST_F(IntegerDigitsCallableTest, ANegativeNumberGivesTheBase) {
    EXPECT_EQ(call(integer(7), std::any(integer(-25))), integer(7));
}

TEST_F(IntegerDigitsCallableTest, TheStepMeetsTheMostSignificantDigitFirstAndTheLastDigitLast) {
    EXPECT_EQ(call(integer(9), std::any(integer(437))), integer(9040307));
}

TEST_F(IntegerDigitsCallableTest, AppliesTheStepThroughTheOwnerOncePerDigit) {
    EXPECT_CALL(apply_function, apply_function(_, Ref(owner), _, _)).Times(3);
    call(integer(0), std::any(integer(437)));
}
