#include <any>
#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/function_value_applier.hpp"

namespace {

struct FunctionValueApplierTest : public ::testing::Test {
    function_value_applier sut;
    record* owner_seen = nullptr;
    std::shared_ptr<const function_definition> subtract =
        std::make_shared<const function_definition>(function_definition{
            .name = "subtract",
            .function_type = nullptr,
            .callable = [this](record& owner, size_t& remaining_steps, const std::any* arguments) {
                owner_seen = &owner;
                --remaining_steps;
                return std::any(std::any_cast<int>(arguments[0]) - std::any_cast<int>(arguments[1]));
            }});
    record owner{.output = {}, .steps = 0, .subcalls = {}};
    size_t remaining_steps = 9;
};

}

TEST_F(FunctionValueApplierTest, ItRunsTheDefinitionOnTheArguments) {
    const function_value applied{.definition = subtract, .captured = {}};
    EXPECT_EQ(std::any_cast<int>(sut.apply_function_value(applied, owner, remaining_steps, {10, 3})), 7);
}

TEST_F(FunctionValueApplierTest, CapturedArgumentsComeFirst) {
    const function_value applied{.definition = subtract, .captured = {std::any(10)}};
    EXPECT_EQ(std::any_cast<int>(sut.apply_function_value(applied, owner, remaining_steps, {3})), 7);
}

TEST_F(FunctionValueApplierTest, ItPassesOnTheRecordAndTheCounter) {
    const function_value applied{.definition = subtract, .captured = {}};
    sut.apply_function_value(applied, owner, remaining_steps, {10, 3});
    EXPECT_EQ(owner_seen, &owner);
    EXPECT_EQ(remaining_steps, 8u);
}
