#include <any>
#include <cstddef>
#include <string>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/text_length_callable.hpp"
#include "value_objects/integer.hpp"

namespace {

struct TextLengthCallableTest : public ::testing::Test {
    text_length_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    integer call(std::string text) {
        const std::any arguments[] = {std::any(std::move(text))};
        return std::any_cast<integer>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(TextLengthCallableTest, CountsTheCharacters) {
    EXPECT_EQ(call("hello"), integer(5));
}

TEST_F(TextLengthCallableTest, TheEmptyTextHasLengthZero) {
    EXPECT_EQ(call(""), integer(0));
}

TEST_F(TextLengthCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call("ab");
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
