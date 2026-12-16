#include <cstddef>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/boolean_xor_callable.hpp"

namespace {

struct BooleanXorCallableTest : public ::testing::Test {
    boolean_xor_callable sut;
    record owner{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::vector<bool> call(std::vector<bool> left, std::vector<bool> right) {
        const size_t row_count = left.size();
        return sut(owner, remaining_steps, columns{.row_count = row_count, .bits = {left, right}});
    }
};

}


TEST_F(BooleanXorCallableTest, IsTrueOnlyWhenTheArgumentsDiffer) {
    EXPECT_EQ(call({true}, {true}), (std::vector<bool>{false}));
    EXPECT_EQ(call({true}, {false}), (std::vector<bool>{true}));
    EXPECT_EQ(call({false}, {true}), (std::vector<bool>{true}));
    EXPECT_EQ(call({false}, {false}), (std::vector<bool>{false}));
}

TEST_F(BooleanXorCallableTest, ComputesEveryRowFromThatRowsArgumentsAlone) {
    const std::vector<bool> given = call({true, true, false, false}, {true, false, true, false});
    const std::vector<bool> expected{false, true, true, false};
    EXPECT_EQ(given, expected);
}

TEST_F(BooleanXorCallableTest, GivesOneBitPerRow) {
    EXPECT_EQ(call({true, false, true, false, true}, {false, false, true, true, true}).size(), 5u);
}

TEST_F(BooleanXorCallableTest, GivesNoBitsOnNoRows) {
    EXPECT_TRUE(call({}, {}).empty());
}

TEST_F(BooleanXorCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call({true, false, true}, {false, false, true});
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
