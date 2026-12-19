#include <cstddef>
#include <stdexcept>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/wire_chooser.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

using wires_t = std::vector<node_id>;
using proposals_t = std::vector<wires_t>;

constexpr size_t k_billion = 1000000000;

struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// The temperature is 1. A group is drawn out of a billion, scaled to the total weight of the groups, which are in the
// order their first set was proposed; a group of several sets takes a second draw over them, in proposal order.
//
// One wire against two: weights 1 and e^-1, the first group taken on draws under 1 / (1 + e^-1) of a billion,
// 731058578.6. Three wires against one: weights e^-2 and 1, the first taken under 1 / (1 + e^2), 119202922.0. One,
// two and three wires: weights 1, e^-1 and e^-2, the lines at 665240955.8 and 909969426.8.
struct WireChooserTest : public ::testing::Test {
    NiceMock<MockDraw> draw;
    wire_chooser<NiceMock<MockDraw>> sut{draw, 1.0};

    wires_t one{1};
    wires_t two{2, 3};
    wires_t other_two{7, 8};
    wires_t third_two{9, 10};
    wires_t three{4, 5, 6};
};

}

TEST_F(WireChooserTest, OneProposalIsChosenWithoutADraw) {
    StrictMock<MockDraw> strict_draw;
    wire_chooser<StrictMock<MockDraw>> chooser{strict_draw, 1.0};
    EXPECT_EQ(chooser.choose_wires({three}), three);
}

TEST_F(WireChooserTest, OneEmptyProposalIsChosenWithoutADraw) {
    StrictMock<MockDraw> strict_draw;
    wire_chooser<StrictMock<MockDraw>> chooser{strict_draw, 1.0};
    EXPECT_EQ(chooser.choose_wires({{}}), wires_t{});
}

TEST_F(WireChooserTest, NoProposalIsRefused) {
    EXPECT_THROW(sut.choose_wires({}), std::logic_error);
}

TEST_F(WireChooserTest, AGroupOfOneSetTakesOneDrawOutOfABillion) {
    StrictMock<MockDraw> strict_draw;
    wire_chooser<StrictMock<MockDraw>> chooser{strict_draw, 1.0};
    EXPECT_CALL(strict_draw, draw(k_billion)).WillOnce(Return(0));
    EXPECT_EQ(chooser.choose_wires({one, two}), one);
}

TEST_F(WireChooserTest, AGroupOfSeveralSetsTakesASecondDrawOverThem) {
    StrictMock<MockDraw> strict_draw;
    wire_chooser<StrictMock<MockDraw>> chooser{strict_draw, 1.0};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(k_billion)).WillOnce(Return(0));
    EXPECT_CALL(strict_draw, draw(2)).WillOnce(Return(1));
    EXPECT_EQ(chooser.choose_wires({two, other_two}), other_two);
}

TEST_F(WireChooserTest, ALowDrawChoosesTheFewestWires) {
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(0));
    EXPECT_EQ(sut.choose_wires({one, two, three}), one);
}

TEST_F(WireChooserTest, TheHighestDrawChoosesTheLastGroup) {
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(k_billion - 1));
    EXPECT_EQ(sut.choose_wires({one, two, three}), three);
}

TEST_F(WireChooserTest, FewerWiresAreChosenJustBelowTheLineWeighingOneAgainstEToTheMinusOne) {
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(731058578));
    EXPECT_EQ(sut.choose_wires({one, two}), one);
}

TEST_F(WireChooserTest, MoreWiresAreChosenJustAboveTheLineWeighingOneAgainstEToTheMinusOne) {
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(731058579));
    EXPECT_EQ(sut.choose_wires({one, two}), two);
}

TEST_F(WireChooserTest, AnEmptySetWeighsAgainstOneWireAsOneWireAgainstTwo) {
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(731058578));
    EXPECT_EQ(sut.choose_wires({{}, one}), wires_t{});
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(731058579));
    EXPECT_EQ(sut.choose_wires({{}, one}), one);
}

TEST_F(WireChooserTest, TheGroupsAreDrawnInTheOrderTheirFirstSetWasProposed) {
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(119202922));
    EXPECT_EQ(sut.choose_wires({three, one}), three);
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(119202923));
    EXPECT_EQ(sut.choose_wires({three, one}), one);
}

TEST_F(WireChooserTest, TheWeightIsCountedFromTheFewestWiresNotFromNone) {
    // Two wires against four weigh as one against three: e^0 and e^-2.
    const wires_t four{11, 12, 13, 14};
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(880797077));
    EXPECT_EQ(sut.choose_wires({two, four}), two);
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(880797078));
    EXPECT_EQ(sut.choose_wires({two, four}), four);
}

TEST_F(WireChooserTest, ThreeGroupsSplitTheDrawsAtTheirWeightsLines) {
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(665240955));
    EXPECT_EQ(sut.choose_wires({one, two, three}), one);
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(665240956));
    EXPECT_EQ(sut.choose_wires({one, two, three}), two);
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(909969426));
    EXPECT_EQ(sut.choose_wires({one, two, three}), two);
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(909969427));
    EXPECT_EQ(sut.choose_wires({one, two, three}), three);
}

TEST_F(WireChooserTest, AHigherTemperatureMakesMoreWiresLikelier) {
    // At temperature 2, three wires against one weigh e^-1 against 1, as two against one do at temperature 1.
    wire_chooser<NiceMock<MockDraw>> warm{draw, 2.0};
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(731058578));
    EXPECT_EQ(warm.choose_wires({one, three}), one);
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(731058579));
    EXPECT_EQ(warm.choose_wires({one, three}), three);
}

TEST_F(WireChooserTest, AVeryHighTemperatureWeighsTheGroupsAlike) {
    wire_chooser<NiceMock<MockDraw>> hot{draw, 1e12};
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(499999999));
    EXPECT_EQ(hot.choose_wires({one, three}), one);
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(500000001));
    EXPECT_EQ(hot.choose_wires({one, three}), three);
}

TEST_F(WireChooserTest, AGroupWeighsTheSameHoweverManySetsItHas) {
    // Two sets of two wires against one of one: still e^-1 against 1, the group of two first.
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(268941421));
    ON_CALL(draw, draw(2)).WillByDefault(Return(0));
    EXPECT_EQ(sut.choose_wires({two, one, other_two}), two);
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(268941422));
    EXPECT_EQ(sut.choose_wires({two, one, other_two}), one);
}

TEST_F(WireChooserTest, ASetIsChosenUniformlyFromItsGroupInProposalOrder) {
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(0));
    const proposals_t proposals{two, one, other_two, three, third_two};
    ON_CALL(draw, draw(3)).WillByDefault(Return(0));
    EXPECT_EQ(sut.choose_wires(proposals), two);
    ON_CALL(draw, draw(3)).WillByDefault(Return(1));
    EXPECT_EQ(sut.choose_wires(proposals), other_two);
    ON_CALL(draw, draw(3)).WillByDefault(Return(2));
    EXPECT_EQ(sut.choose_wires(proposals), third_two);
}

TEST_F(WireChooserTest, TheSecondDrawIsBoundedByTheChosenGroupsSize) {
    StrictMock<MockDraw> strict_draw;
    wire_chooser<StrictMock<MockDraw>> chooser{strict_draw, 1.0};
    InSequence order;
    EXPECT_CALL(strict_draw, draw(k_billion)).WillOnce(Return(k_billion - 1));
    EXPECT_CALL(strict_draw, draw(2)).WillOnce(Return(0));
    EXPECT_EQ(chooser.choose_wires({one, one, two, three, three}), three);
}

TEST_F(WireChooserTest, ASetProposedTwiceIsChosenFromItsGroupEitherWay) {
    ON_CALL(draw, draw(k_billion)).WillByDefault(Return(0));
    ON_CALL(draw, draw(2)).WillByDefault(Return(1));
    EXPECT_EQ(sut.choose_wires({one, one}), one);
}
