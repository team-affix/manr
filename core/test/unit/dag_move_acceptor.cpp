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
struct MockChoose {
    MOCK_METHOD(size_t, choose, (const choice_options&));
};

// The temperature is 2 unless a test sets it. A move saving 2 nodes weighs 1 and keeping e^-1: keeping's share of a
// billion is 1 / (1 + e) of it, 268941421.4. A move saving nothing weighs as much as keeping.
struct DagMoveAcceptorTest : public ::testing::Test {
    NiceMock<MockGetTemperature> get_temperature;
    NiceMock<MockChoose> choose;
    dag_move_acceptor<NiceMock<MockGetTemperature>, NiceMock<MockChoose>> sut{get_temperature, choose};

    void SetUp() override { ON_CALL(get_temperature, get_temperature()).WillByDefault(Return(2.0)); }
};

}

TEST_F(DagMoveAcceptorTest, KeepingAndMovingAreTwoOptionsKeepingFirstWeighedOverABillion) {
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {268941422, 731058578}})).WillOnce(Return(0));
    sut.accept_move(2);
}

TEST_F(DagMoveAcceptorTest, TheMoveIsAcceptedWhenTheSecondOptionIsChosen) {
    ON_CALL(choose, choose(_)).WillByDefault(Return(1));
    EXPECT_TRUE(sut.accept_move(2));
    ON_CALL(choose, choose(_)).WillByDefault(Return(0));
    EXPECT_FALSE(sut.accept_move(2));
}

TEST_F(DagMoveAcceptorTest, AMoveThatSavesNothingWeighsAsMuchAsKeeping) {
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {500000000, 500000000}})).WillOnce(Return(0));
    sut.accept_move(0);
}

TEST_F(DagMoveAcceptorTest, ALowerTemperatureFavoursTheSmallerModelMoreSteeply) {
    // At temperature 1 keeping's share is 1 / (1 + e^2) of a billion, 119202922.0, rounded up.
    ON_CALL(get_temperature, get_temperature()).WillByDefault(Return(1.0));
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {119202923, 880797077}})).WillOnce(Return(0));
    sut.accept_move(2);
}

TEST_F(DagMoveAcceptorTest, TheTemperatureIsReadAfreshForEveryMove) {
    EXPECT_CALL(get_temperature, get_temperature()).Times(2).WillRepeatedly(Return(2.0));
    sut.accept_move(1);
    sut.accept_move(1);
}

TEST_F(DagMoveAcceptorTest, AHugeGainLeavesKeepingNoWeightWithoutOverflowing) {
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {0, 1000000000}})).WillOnce(Return(1));
    EXPECT_TRUE(sut.accept_move(1000000));
}
