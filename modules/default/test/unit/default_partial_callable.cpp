#include <any>
#include <memory>
#include <gtest/gtest.h>
#include "infrastructure/default_partial_callable.hpp"
#include "value_objects/function_value.hpp"

namespace {

struct DefaultPartialCallableTest : public ::testing::Test {
    default_partial_callable sut{2};
    std::shared_ptr<const function_definition> applied = std::make_shared<const function_definition>(
        function_definition{.name = "f", .function_type = nullptr, .callable = {}, .expression = nullptr});
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
};

}

TEST_F(DefaultPartialCallableTest, CapturesItsArgumentsAfterWhatTheFunctionHasCapturedAlready) {
    const std::any arguments[] = {std::any(function_value{.definition = applied, .captured = {std::any(1)}}),
                                  std::any(2), std::any(3), std::any(4)};
    const function_value made = std::any_cast<function_value>(sut(owner, remaining_steps, arguments));
    EXPECT_EQ(made.definition, applied);
    ASSERT_EQ(made.captured.size(), 3u);
    EXPECT_EQ(std::any_cast<int>(made.captured[0]), 1);
    EXPECT_EQ(std::any_cast<int>(made.captured[1]), 2);
    EXPECT_EQ(std::any_cast<int>(made.captured[2]), 3);
}
