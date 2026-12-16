#include <cstddef>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/boolean_not_callable.hpp"

namespace {

struct BooleanNotCallableTest : public ::testing::Test {
    boolean_not_callable sut;
    record owner{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::vector<bool> call(std::vector<bool> argument) {
        const size_t row_count = argument.size();
        return sut(owner, remaining_steps, columns{.row_count = row_count, .bits = {argument}});
    }
};

}

TEST_F(BooleanNotCallableTest, TurnsTrueIntoFalse) {
    EXPECT_EQ(call({true}), (std::vector<bool>{false}));
}

TEST_F(BooleanNotCallableTest, TurnsFalseIntoTrue) {
    EXPECT_EQ(call({false}), (std::vector<bool>{true}));
}

TEST_F(BooleanNotCallableTest, ComputesEveryRowFromThatRowsArgumentAlone) {
    EXPECT_EQ(call({true, false, false, true, false}), (std::vector<bool>{false, true, true, false, true}));
}

TEST_F(BooleanNotCallableTest, GivesNoBitsOnNoRows) {
    EXPECT_TRUE(call({}).empty());
}

TEST_F(BooleanNotCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call({true, false, true});
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
