#include <cstddef>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/newest_wire_ranker.hpp"

namespace {

struct NewestWireRankerTest : public ::testing::Test {
    newest_wire_ranker sut;
    const bit_column column = bit_column::pack({true, false});
    const std::vector<const bit_column*> candidates{&column, &column, &column, &column};
};

}

TEST_F(NewestWireRankerTest, RanksTheLastCandidatesFirstAsManyAsAskedFor) {
    EXPECT_EQ(sut.rank_wires({}, candidates, column, 3), (std::vector<size_t>{3, 2, 1}));
}

TEST_F(NewestWireRankerTest, GivesEveryCandidateWhenAskedForMore) {
    EXPECT_EQ(sut.rank_wires({}, candidates, column, 9), (std::vector<size_t>{3, 2, 1, 0}));
}
