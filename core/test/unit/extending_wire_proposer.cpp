#include <cstddef>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "proposers/extending_wire_proposer.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

using wires_t = std::vector<node_id>;
using proposals_t = std::vector<wires_t>;

struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};
struct MockTrimWires {
    MOCK_METHOD(wires_t, trim_wires, (const wire_request&, const wires_t&));
};

// Candidates 1 to 5, the cut's current wires 1 and 2, and two added. By default trimming keeps every wire.
struct ExtendingWireProposerTest : public ::testing::Test {
    NiceMock<MockDraw> draw;
    NiceMock<MockTrimWires> trim_wires;
    extending_wire_proposer<NiceMock<MockDraw>, NiceMock<MockTrimWires>> sut{draw, trim_wires, 2};

    std::vector<node_id> candidates{1, 2, 3, 4, 5};
    std::vector<node_id> current{1, 2};
    std::vector<cut_row> rows;
    wire_request request{.candidates = &candidates, .current = &current, .rows = &rows, .reads_arguments = false};

    void SetUp() override {
        ON_CALL(trim_wires, trim_wires(_, _)).WillByDefault([](const wire_request&, const wires_t& wires) {
            return wires;
        });
    }
};

}

TEST_F(ExtendingWireProposerTest, TheCurrentWiresWithTheNewOnesDrawnAreTrimmedIntoTheOneProposal) {
    EXPECT_CALL(draw, draw(5)).WillOnce(Return(4)).WillOnce(Return(2));
    EXPECT_CALL(trim_wires, trim_wires(Eq(request), wires_t{1, 2, 5, 3})).WillOnce(Return(wires_t{5, 3}));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{5, 3}}));
}

TEST_F(ExtendingWireProposerTest, DrawingStopsOnceEnoughAreAdded) {
    StrictMock<MockDraw> strict_draw;
    extending_wire_proposer<StrictMock<MockDraw>, NiceMock<MockTrimWires>> proposer{strict_draw, trim_wires, 2};
    EXPECT_CALL(strict_draw, draw(5)).WillOnce(Return(2)).WillOnce(Return(3));
    EXPECT_EQ(proposer.propose_wires(request), (proposals_t{{1, 2, 3, 4}}));
}

TEST_F(ExtendingWireProposerTest, ACurrentWireDrawnIsSkipped) {
    StrictMock<MockDraw> strict_draw;
    extending_wire_proposer<StrictMock<MockDraw>, NiceMock<MockTrimWires>> proposer{strict_draw, trim_wires, 2};
    EXPECT_CALL(strict_draw, draw(5))
        .WillOnce(Return(0))
        .WillOnce(Return(2))
        .WillOnce(Return(1))
        .WillOnce(Return(4));
    EXPECT_EQ(proposer.propose_wires(request), (proposals_t{{1, 2, 3, 5}}));
}

TEST_F(ExtendingWireProposerTest, ANewWireDrawnAgainIsAddedOnce) {
    EXPECT_CALL(draw, draw(5)).WillOnce(Return(2)).WillOnce(Return(2)).WillOnce(Return(3));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{1, 2, 3, 4}}));
}

TEST_F(ExtendingWireProposerTest, DrawingStopsAfterFourDrawsPerWireAdded) {
    StrictMock<MockDraw> strict_draw;
    extending_wire_proposer<StrictMock<MockDraw>, NiceMock<MockTrimWires>> proposer{strict_draw, trim_wires, 2};
    EXPECT_CALL(strict_draw, draw(5)).Times(8).WillRepeatedly(Return(1));
    EXPECT_CALL(trim_wires, trim_wires(_, wires_t{1, 2})).WillOnce(Return(wires_t{1, 2}));
    EXPECT_EQ(proposer.propose_wires(request), (proposals_t{{1, 2}}));
}

TEST_F(ExtendingWireProposerTest, FewerAreAddedWhenTheDrawsRunOut) {
    StrictMock<MockDraw> strict_draw;
    extending_wire_proposer<StrictMock<MockDraw>, NiceMock<MockTrimWires>> proposer{strict_draw, trim_wires, 2};
    EXPECT_CALL(strict_draw, draw(5)).Times(8).WillOnce(Return(4)).WillRepeatedly(Return(0));
    EXPECT_EQ(proposer.propose_wires(request), (proposals_t{{1, 2, 5}}));
}

TEST_F(ExtendingWireProposerTest, FewerAreAddedWhenTooFewCandidatesAreNew) {
    candidates = {1, 2, 3};
    EXPECT_CALL(draw, draw(3)).Times(8).WillOnce(Return(2)).WillRepeatedly(Return(1));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{1, 2, 3}}));
}

TEST_F(ExtendingWireProposerTest, NoCandidatesDrawNothingAndTrimTheCurrentWires) {
    StrictMock<MockDraw> strict_draw;
    extending_wire_proposer<StrictMock<MockDraw>, NiceMock<MockTrimWires>> proposer{strict_draw, trim_wires, 2};
    candidates.clear();
    EXPECT_CALL(trim_wires, trim_wires(Eq(request), wires_t{1, 2})).WillOnce(Return(wires_t{2}));
    EXPECT_EQ(proposer.propose_wires(request), (proposals_t{{2}}));
}

TEST_F(ExtendingWireProposerTest, AddingNoneDrawsNothingAndTrimsTheCurrentWires) {
    StrictMock<MockDraw> strict_draw;
    extending_wire_proposer<StrictMock<MockDraw>, NiceMock<MockTrimWires>> proposer{strict_draw, trim_wires, 0};
    EXPECT_CALL(trim_wires, trim_wires(Eq(request), wires_t{1, 2})).WillOnce(Return(wires_t{1}));
    EXPECT_EQ(proposer.propose_wires(request), (proposals_t{{1}}));
}

TEST_F(ExtendingWireProposerTest, ACutWithNoWiresIsExtendedFromNone) {
    current.clear();
    EXPECT_CALL(draw, draw(5)).WillOnce(Return(0)).WillOnce(Return(1));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{1, 2}}));
}

TEST_F(ExtendingWireProposerTest, ACutWithNoWiresAndNoCandidatesTrimsNone) {
    current.clear();
    candidates.clear();
    EXPECT_CALL(trim_wires, trim_wires(_, wires_t{})).WillOnce(Return(wires_t{}));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{}}));
}

TEST_F(ExtendingWireProposerTest, TheCurrentWiresComeFirstInTheirOrder) {
    current = {4, 1};
    EXPECT_CALL(draw, draw(5)).WillOnce(Return(4)).WillOnce(Return(1));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{4, 1, 5, 2}}));
}

TEST_F(ExtendingWireProposerTest, ACurrentWireThatIsNoCandidateIsKept) {
    current = {9};
    EXPECT_CALL(draw, draw(5)).WillOnce(Return(0)).WillOnce(Return(4));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{9, 1, 5}}));
}

TEST_F(ExtendingWireProposerTest, TheTrimmerIsHandedTheRequest) {
    EXPECT_CALL(draw, draw(5)).WillOnce(Return(2)).WillOnce(Return(3));
    EXPECT_CALL(trim_wires, trim_wires(_, _)).WillOnce([this](const wire_request& passed, const wires_t& wires) {
        EXPECT_EQ(passed.candidates, &candidates);
        EXPECT_EQ(passed.current, &current);
        EXPECT_EQ(passed.rows, &rows);
        EXPECT_FALSE(passed.reads_arguments);
        return wires;
    });
    sut.propose_wires(request);
}

TEST_F(ExtendingWireProposerTest, TheDefaultAddsFourWithinSixteenDraws) {
    extending_wire_proposer<NiceMock<MockDraw>, NiceMock<MockTrimWires>> proposer{draw, trim_wires};
    candidates = {1, 2, 3, 4, 5, 6, 7, 8};
    EXPECT_CALL(draw, draw(8)).Times(16).WillRepeatedly(Return(0));
    EXPECT_EQ(proposer.propose_wires(request), (proposals_t{{1, 2}}));
    EXPECT_EQ(k_core_default_added_wires, 4u);
}

TEST_F(ExtendingWireProposerTest, TheDefaultStopsAfterFourNewWires) {
    extending_wire_proposer<NiceMock<MockDraw>, NiceMock<MockTrimWires>> proposer{draw, trim_wires};
    candidates = {1, 2, 3, 4, 5, 6, 7, 8};
    EXPECT_CALL(draw, draw(8))
        .WillOnce(Return(2))
        .WillOnce(Return(3))
        .WillOnce(Return(4))
        .WillOnce(Return(5));
    EXPECT_EQ(proposer.propose_wires(request), (proposals_t{{1, 2, 3, 4, 5, 6}}));
}
