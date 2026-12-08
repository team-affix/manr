#include <any>
#include <cstddef>
#include <string>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/text_upper_callable.hpp"

namespace {

struct TextUpperCallableTest : public ::testing::Test {
    text_upper_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::string call(std::string text) {
        const std::any arguments[] = {std::any(std::move(text))};
        return std::any_cast<std::string>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(TextUpperCallableTest, UpperCasesLetters) {
    EXPECT_EQ(call("Hey"), "HEY");
}

TEST_F(TextUpperCallableTest, LeavesOtherCharactersAlone) {
    EXPECT_EQ(call("a1 b-!"), "A1 B-!");
}

TEST_F(TextUpperCallableTest, TheEmptyTextStaysEmpty) {
    EXPECT_EQ(call(""), "");
}

TEST_F(TextUpperCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call("ab");
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
