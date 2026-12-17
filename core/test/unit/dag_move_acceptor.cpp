#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_move_acceptor.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockGetTemperature {
    MOCK_METHOD(double, get_temperature, (), (const));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// The temperature is 2 unless a test sets it. A move saving 2 nodes weighs 1 and keeping e^-1: keeping wins on draws
// under 1 / (1 + e) of a billion, 268941421.4. A move saving nothing weighs as much as keeping: it wins on draws from
// half a billion up.
struct DagMoveAcceptorTest : public ::testing::Test {
    NiceMock<MockGetTemperature> get_temperature;
    NiceMock<MockDraw> draw;
    dag_move_acceptor<NiceMock<MockGetTemperature>, NiceMock<MockDraw>> sut{get_temperature, draw};

    void SetUp() override { ON_CALL(get_temperature, get_temperature()).WillByDefault(Return(2.0)); }
};

}

TEST_F(DagMoveAcceptorTest, OneNumberIsDrawnOutOfABillion) {
    EXPECT_CALL(draw, draw(1000000000u)).WillOnce(Return(0));
    sut.accept_move(2);
}

TEST_F(DagMoveAcceptorTest, AMoveThatShrinksTheModelIsLikelierThanKeepingIt) {
    ON_CALL(draw, draw(_)).WillByDefault(Return(268941421));
    EXPECT_FALSE(sut.accept_move(2));
    ON_CALL(draw, draw(_)).WillByDefault(Return(268941422));
    EXPECT_TRUE(sut.accept_move(2));
}

TEST_F(DagMoveAcceptorTest, AMoveThatSavesNothingIsAsLikelyAsKeeping) {
    ON_CALL(draw, draw(_)).WillByDefault(Return(499999999));
    EXPECT_FALSE(sut.accept_move(0));
    ON_CALL(draw, draw(_)).WillByDefault(Return(500000000));
    EXPECT_TRUE(sut.accept_move(0));
}

TEST_F(DagMoveAcceptorTest, ALowerTemperatureFavoursTheSmallerModelMoreSteeply) {
    // At temperature 1 keeping wins under 1 / (1 + e^2) of a billion, 119202922.0.
    ON_CALL(get_temperature, get_temperature()).WillByDefault(Return(1.0));
    ON_CALL(draw, draw(_)).WillByDefault(Return(119202921));
    EXPECT_FALSE(sut.accept_move(2));
    ON_CALL(draw, draw(_)).WillByDefault(Return(119202923));
    EXPECT_TRUE(sut.accept_move(2));
}

TEST_F(DagMoveAcceptorTest, TheTemperatureIsReadAfreshForEveryMove) {
    EXPECT_CALL(get_temperature, get_temperature()).Times(2).WillRepeatedly(Return(2.0));
    sut.accept_move(1);
    sut.accept_move(1);
}

TEST_F(DagMoveAcceptorTest, AHugeGainIsAlwaysAcceptedWithoutOverflowing) {
    ON_CALL(draw, draw(_)).WillByDefault(Return(0));
    EXPECT_TRUE(sut.accept_move(1000000));
}
