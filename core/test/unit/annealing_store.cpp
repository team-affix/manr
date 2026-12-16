#include <stdexcept>
#include <gtest/gtest.h>
#include "infrastructure/annealing_store.hpp"

namespace {

struct AnnealingStoreTest : public ::testing::Test {
    annealing_store sut{2.0, 200};
};

}

TEST_F(AnnealingStoreTest, HoldsTheTemperatureItWasMadeWith) {
    EXPECT_DOUBLE_EQ(sut.get_temperature(), 2.0);
}

TEST_F(AnnealingStoreTest, HoldsTheGrowingPermilleItWasMadeWith) {
    EXPECT_EQ(sut.get_growing_permille(), 200u);
}

TEST_F(AnnealingStoreTest, ASetTemperatureIsReadBack) {
    sut.set_temperature(0.5);
    EXPECT_DOUBLE_EQ(sut.get_temperature(), 0.5);
}

TEST_F(AnnealingStoreTest, ASetGrowingPermilleIsReadBack) {
    sut.set_growing_permille(750);
    EXPECT_EQ(sut.get_growing_permille(), 750u);
}

TEST_F(AnnealingStoreTest, SettingTheTemperatureLeavesTheGrowingPermille) {
    sut.set_temperature(7.0);
    EXPECT_EQ(sut.get_growing_permille(), 200u);
}

TEST_F(AnnealingStoreTest, SettingTheGrowingPermilleLeavesTheTemperature) {
    sut.set_growing_permille(0);
    EXPECT_DOUBLE_EQ(sut.get_temperature(), 2.0);
}

TEST_F(AnnealingStoreTest, AGrowingPermilleOfAThousandIsAccepted) {
    sut.set_growing_permille(1000);
    EXPECT_EQ(sut.get_growing_permille(), 1000u);
}

TEST_F(AnnealingStoreTest, ATemperatureOfZeroIsRefused) {
    EXPECT_THROW(sut.set_temperature(0.0), std::logic_error);
}

TEST_F(AnnealingStoreTest, ANegativeTemperatureIsRefused) {
    EXPECT_THROW(sut.set_temperature(-1.0), std::logic_error);
}

TEST_F(AnnealingStoreTest, AGrowingPermilleOverAThousandIsRefused) {
    EXPECT_THROW(sut.set_growing_permille(1001), std::logic_error);
}
