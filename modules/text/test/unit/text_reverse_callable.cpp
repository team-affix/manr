#include <any>
#include <cstddef>
#include <string>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/text_reverse_callable.hpp"

namespace {

struct TextReverseCallableTest : public ::testing::Test {
    text_reverse_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::string call(std::string text) {
        const std::any arguments[] = {std::any(std::move(text))};
        return std::any_cast<std::string>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(TextReverseCallableTest, GivesTheCharactersInReverseOrder) {
    EXPECT_EQ(call("abc"), "cba");
}

TEST_F(TextReverseCallableTest, TheEmptyTextStaysEmpty) {
    EXPECT_EQ(call(""), "");
}

TEST_F(TextReverseCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call("ab");
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
