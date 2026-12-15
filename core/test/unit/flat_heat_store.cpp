#include <gtest/gtest.h>
#include "infrastructure/flat_heat_store.hpp"
#include "infrastructure/reach_store.hpp"

namespace {

struct FlatHeatStoreTest : public ::testing::Test {
    flat_heat_store sut;
};

}

TEST_F(FlatHeatStoreTest, EveryNodeHasTheMostHeat) {
    EXPECT_EQ(sut.get_heat(1), k_core_max_heat);
    EXPECT_EQ(sut.get_heat(42), k_core_max_heat);
}

TEST_F(FlatHeatStoreTest, ANodeNeverListedHasTheMostHeatToo) {
    EXPECT_EQ(sut.get_heat(0), k_core_max_heat);
}
