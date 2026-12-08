#include <any>
#include <cstddef>
#include <string>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/text_concat_callable.hpp"

namespace {

struct TextConcatCallableTest : public ::testing::Test {
    text_concat_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::string call(std::string left, std::string right) {
        const std::any arguments[] = {std::any(std::move(left)), std::any(std::move(right))};
        return std::any_cast<std::string>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(TextConcatCallableTest, PutsTheSecondTextAfterTheFirst) {
    EXPECT_EQ(call("ab", "cd"), "abcd");
}

TEST_F(TextConcatCallableTest, AnEmptyTextAddsNothing) {
    EXPECT_EQ(call("", "x"), "x");
    EXPECT_EQ(call("x", ""), "x");
}

TEST_F(TextConcatCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call("a", "b");
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
