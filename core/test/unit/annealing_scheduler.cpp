#include <cstddef>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/annealing_scheduler.hpp"

namespace {

using ::testing::_;
using ::testing::DoubleEq;
using ::testing::NiceMock;

struct MockSetTemperature {
    MOCK_METHOD(void, set_temperature, (double));
};
struct MockSetGrowingPermille {
    MOCK_METHOD(void, set_growing_permille, (size_t));
};

using scheduler_t = annealing_scheduler<NiceMock<MockSetTemperature>, NiceMock<MockSetGrowingPermille>>;

// Cold at temperature 1 and 100 growing in a thousand, hot at 5 and 300. A cycle is 6 moves: 2 held hot (moves 0 and
// 1), then 4 cooling (moves 2 to 5, lift 1, 3/4, 1/2, 1/4). Each cycle's peak keeps half the last one's lift.
struct AnnealingSchedulerTest : public ::testing::Test {
    NiceMock<MockSetTemperature> set_temperature;
    NiceMock<MockSetGrowingPermille> set_growing_permille;
    scheduler_t sut = make_sut(300, 500);

    scheduler_t make_sut(size_t hot_growing_permille, size_t decay_permille) {
        return scheduler_t{set_temperature, set_growing_permille, 1.0, 5.0, 100, hot_growing_permille, 2, 4,
                           decay_permille};
    }
    void expect_set(double temperature, size_t growing_permille) {
        EXPECT_CALL(set_temperature, set_temperature(DoubleEq(temperature)));
        EXPECT_CALL(set_growing_permille, set_growing_permille(growing_permille));
    }
};

}

TEST_F(AnnealingSchedulerTest, EveryMoveSetsTheTemperatureAndTheGrowingPermilleOnce) {
    EXPECT_CALL(set_temperature, set_temperature(_)).Times(1);
    EXPECT_CALL(set_growing_permille, set_growing_permille(_)).Times(1);
    sut.schedule(3);
}

TEST_F(AnnealingSchedulerTest, TheFirstMoveIsAtThePeak) {
    expect_set(5.0, 300);
    sut.schedule(0);
}

TEST_F(AnnealingSchedulerTest, TheLastHotMoveHoldsThePeak) {
    expect_set(5.0, 300);
    sut.schedule(1);
}

TEST_F(AnnealingSchedulerTest, TheFirstCoolingMoveStartsFromThePeak) {
    expect_set(5.0, 300);
    sut.schedule(2);
}

TEST_F(AnnealingSchedulerTest, HalfwayThroughCoolingIsHalfwayBetweenPeakAndCold) {
    expect_set(3.0, 200);
    sut.schedule(4);
}

TEST_F(AnnealingSchedulerTest, TheLastCoolingMoveIsOneStepAboveCold) {
    expect_set(2.0, 150);
    sut.schedule(5);
}

TEST_F(AnnealingSchedulerTest, TheSecondCyclePeaksAtTheDecayedLift) {
    expect_set(3.0, 200);
    sut.schedule(6);
}

TEST_F(AnnealingSchedulerTest, TheSecondCycleCoolsFromItsDecayedPeak) {
    expect_set(2.0, 150);
    sut.schedule(10);
}

TEST_F(AnnealingSchedulerTest, TheThirdCyclePeaksAtAQuarterOfTheFirstLift) {
    expect_set(2.0, 150);
    sut.schedule(12);
}

TEST_F(AnnealingSchedulerTest, ADecayOfAThousandKeepsEveryPeak) {
    scheduler_t kept = make_sut(300, 1000);
    expect_set(5.0, 300);
    kept.schedule(6);
    expect_set(5.0, 300);
    kept.schedule(61);
    expect_set(3.0, 200);
    kept.schedule(64);
}

TEST_F(AnnealingSchedulerTest, ADecayOfZeroLeavesLaterCyclesCold) {
    scheduler_t flat = make_sut(300, 0);
    expect_set(5.0, 300);
    flat.schedule(0);
    expect_set(1.0, 100);
    flat.schedule(6);
}

TEST_F(AnnealingSchedulerTest, TheGrowingPermilleRoundsAHalfUp) {
    // A lift of 201 halved is 100.5.
    scheduler_t odd = make_sut(301, 500);
    expect_set(3.0, 201);
    odd.schedule(4);
}

TEST_F(AnnealingSchedulerTest, TheGrowingPermilleRoundsAQuarterDown) {
    // A lift of 201 quartered is 50.25.
    scheduler_t odd = make_sut(301, 500);
    expect_set(2.0, 150);
    odd.schedule(5);
}

TEST_F(AnnealingSchedulerTest, TheGrowingPermilleRoundsThreeQuartersUp) {
    // A lift of 201 times three quarters is 150.75.
    scheduler_t odd = make_sut(301, 500);
    expect_set(4.0, 251);
    odd.schedule(3);
}
