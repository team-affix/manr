#include <cstddef>
#include <random>
#include <set>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/wiring_drawer.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

using wirings_t = std::vector<std::vector<size_t>>;

struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

struct WiringDrawerTest : public ::testing::Test {
    NiceMock<MockDraw> draw;
    wiring_drawer<NiceMock<MockDraw>> sut{draw};
};

TEST_F(WiringDrawerTest, EveryWiringIsListedInCountingOrderWhenTheyFitUnderTheMost) {
    EXPECT_CALL(draw, draw(_)).Times(0);
    EXPECT_EQ(sut.draw_wirings(2, 2, 4), (wirings_t{{0, 0}, {1, 0}, {0, 1}, {1, 1}}));
}

TEST_F(WiringDrawerTest, AnInputMayBeWiredToSeveralParams) {
    EXPECT_EQ(sut.draw_wirings(3, 1, 50), (wirings_t{{0, 0, 0}}));
}

TEST_F(WiringDrawerTest, AFunctionOfNoParamsHasOneWiring) {
    EXPECT_EQ(sut.draw_wirings(0, 3, 50), (wirings_t{{}}));
}

TEST_F(WiringDrawerTest, NoInputsForSomeParamsMeansNoWiring) {
    EXPECT_EQ(sut.draw_wirings(2, 0, 50), wirings_t{});
}

TEST_F(WiringDrawerTest, AMostOfZeroMeansNoWiring) {
    EXPECT_EQ(sut.draw_wirings(1, 3, 0), wirings_t{});
}

TEST_F(WiringDrawerTest, PastTheMostEachParamsInputIsDrawnAmongTheInputs) {
    EXPECT_CALL(draw, draw(3)).WillOnce(Return(2)).WillOnce(Return(0)).WillOnce(Return(1)).WillOnce(Return(1));
    EXPECT_EQ(sut.draw_wirings(2, 3, 2), (wirings_t{{2, 0}, {1, 1}}));
}

TEST_F(WiringDrawerTest, AWiringDrawnAgainIsDrawnAfreshAndListedOnce) {
    EXPECT_CALL(draw, draw(3))
        .WillOnce(Return(2)).WillOnce(Return(0))
        .WillOnce(Return(2)).WillOnce(Return(0))
        .WillOnce(Return(0)).WillOnce(Return(2));
    EXPECT_EQ(sut.draw_wirings(2, 3, 2), (wirings_t{{2, 0}, {0, 2}}));
}

TEST_F(WiringDrawerTest, ExactlyTheMostAreDrawnEvenWhenFarMoreExist) {
    std::mt19937_64 engine(1);
    ON_CALL(draw, draw(20)).WillByDefault([&engine](size_t bound) { return engine() % bound; });
    const wirings_t drawn = sut.draw_wirings(22, 20, 50);
    EXPECT_EQ(drawn.size(), 50u);
    for (const std::vector<size_t>& wiring : drawn) EXPECT_EQ(wiring.size(), 22u);
    EXPECT_EQ(std::set<std::vector<size_t>>(drawn.begin(), drawn.end()).size(), 50u);
}

TEST_F(WiringDrawerTest, ASizeThatWouldOverflowIsStillPastTheMost) {
    StrictMock<MockDraw> strict;
    wiring_drawer<StrictMock<MockDraw>> drawer{strict};
    size_t next = 0;
    EXPECT_CALL(strict, draw(1000)).WillRepeatedly([&next](size_t) { return next++ % 1000; });
    EXPECT_EQ(drawer.draw_wirings(64, 1000, 3).size(), 3u);
}

}
