#include <cstddef>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/move_acceptor.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// At the default temperature, 0.5, a move that adds one node is taken with chance e^-2, about 0.135335: a draw of a
// millionth under 135335.28 takes it. At temperature 1, e^-1 is about 0.367879, so the line is at 367879.44.
struct MoveAcceptorTest : public ::testing::Test {
    NiceMock<MockDraw> draw;
    move_acceptor<NiceMock<MockDraw>> sut{draw};
};

}

TEST_F(MoveAcceptorTest, AMoveThatSavesNodesIsAlwaysAcceptedWithoutDrawing) {
    StrictMock<MockDraw> strict_draw;
    move_acceptor<StrictMock<MockDraw>> strict{strict_draw};
    EXPECT_TRUE(strict.accept_move(3));
}

TEST_F(MoveAcceptorTest, AMoveThatSavesNothingIsAlwaysAcceptedWithoutDrawing) {
    StrictMock<MockDraw> strict_draw;
    move_acceptor<StrictMock<MockDraw>> strict{strict_draw};
    EXPECT_TRUE(strict.accept_move(0));
}

TEST_F(MoveAcceptorTest, AGrowingMoveDrawsOneNumberUnderAMillion) {
    EXPECT_CALL(draw, draw(1000000u)).WillOnce(Return(0));
    sut.accept_move(-1);
}

TEST_F(MoveAcceptorTest, AGrowingMoveIsAcceptedWhenTheDrawIsUnderItsChance) {
    ON_CALL(draw, draw(_)).WillByDefault(Return(135335));
    EXPECT_TRUE(sut.accept_move(-1));
}

TEST_F(MoveAcceptorTest, AGrowingMoveIsRefusedWhenTheDrawIsAtOrOverItsChance) {
    ON_CALL(draw, draw(_)).WillByDefault(Return(135336));
    EXPECT_FALSE(sut.accept_move(-1));
}

TEST_F(MoveAcceptorTest, TheMoreAMoveAddsTheLessLikelyItIsAccepted) {
    ON_CALL(draw, draw(_)).WillByDefault(Return(18315));
    EXPECT_TRUE(sut.accept_move(-2));
    ON_CALL(draw, draw(_)).WillByDefault(Return(18316));
    EXPECT_FALSE(sut.accept_move(-2));
}

TEST_F(MoveAcceptorTest, AHigherTemperatureAcceptsGrowthMoreReadily) {
    move_acceptor<NiceMock<MockDraw>> warm{draw, 1.0};
    ON_CALL(draw, draw(_)).WillByDefault(Return(367879));
    EXPECT_TRUE(warm.accept_move(-1));
    ON_CALL(draw, draw(_)).WillByDefault(Return(367880));
    EXPECT_FALSE(warm.accept_move(-1));
}

TEST_F(MoveAcceptorTest, AHugeGrowthIsAcceptedOnlyOnTheLowestDraw) {
    ON_CALL(draw, draw(_)).WillByDefault(Return(0));
    EXPECT_TRUE(sut.accept_move(-100));
    ON_CALL(draw, draw(_)).WillByDefault(Return(1));
    EXPECT_FALSE(sut.accept_move(-100));
}
