#include <cstddef>
#include <random>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/boolean_majority_callable.hpp"

namespace {

struct BooleanMajorityCallableTest : public ::testing::Test {
    boolean_majority_callable sut;
    record owner{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    bit_column call(std::vector<bool> first, std::vector<bool> second, std::vector<bool> third) {
        const size_t row_count = first.size();
        const columns arguments{.row_count = row_count,
                                .bits = {bit_column::pack(first), bit_column::pack(second), bit_column::pack(third)}};
        return sut(owner, remaining_steps, arguments);
    }

    static bool expect(bool first, bool second, bool third) {
        return int{first} + int{second} + int{third} >= 2;
    }
};

}


TEST_F(BooleanMajorityCallableTest, IsTrueWhenAtLeastTwoArgumentsAreOnAllEightRows) {
    std::vector<bool> first;
    std::vector<bool> second;
    std::vector<bool> third;
    std::vector<bool> expected;
    for (size_t row = 0; row < 8; ++row) {
        first.push_back((row & 1) != 0);
        second.push_back((row & 2) != 0);
        third.push_back((row & 4) != 0);
        expected.push_back(expect(first.back(), second.back(), third.back()));
    }
    EXPECT_EQ(call(first, second, third), bit_column::pack(expected));
}

TEST_F(BooleanMajorityCallableTest, IsAFullAddersCarry) {
    // 1 + 1 with a carry in of 0 carries out; 1 + 0 with a carry in of 0 does not.
    EXPECT_EQ(call({true, true}, {true, false}, {false, false}), bit_column::pack({true, false}));
}

TEST_F(BooleanMajorityCallableTest, GivesNoBitsOnNoRows) {
    EXPECT_EQ(call({}, {}, {}), bit_column::pack({}));
}

TEST_F(BooleanMajorityCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call({true, false, true}, {false, false, true}, {true, true, false});
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}

// Equality with the packed row-by-row result also checks that no bit past the last row is set.
TEST_F(BooleanMajorityCallableTest, GivesTheRowByRowResultOnRowCountsAroundEveryWordBoundary) {
    std::mt19937_64 random(3);
    for (const size_t row_count : {1, 2, 63, 64, 65, 127, 128, 129, 300}) {
        std::vector<bool> first(row_count);
        std::vector<bool> second(row_count);
        std::vector<bool> third(row_count);
        std::vector<bool> expected(row_count);
        for (size_t row = 0; row < row_count; ++row) {
            first[row] = (random() & 1) == 1;
            second[row] = (random() & 1) == 1;
            third[row] = (random() & 1) == 1;
            expected[row] = expect(first[row], second[row], third[row]);
        }
        EXPECT_EQ(call(first, second, third), bit_column::pack(expected)) << row_count;
    }
}
