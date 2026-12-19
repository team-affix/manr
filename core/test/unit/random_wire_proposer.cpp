#include <cstddef>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "proposers/random_wire_proposer.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

using wires_t = std::vector<node_id>;
using proposals_t = std::vector<wires_t>;

struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};
struct MockTestSufficiency {
    MOCK_METHOD(bool, test_sufficiency, (const wire_request&, const wires_t&), (const));
};
struct MockTrimWires {
    MOCK_METHOD(wires_t, trim_wires, (const wire_request&, const wires_t&));
};

// Four candidates, 10 to 40, and at most three drawn. By default no set suffices, and trimming keeps every wire.
struct RandomWireProposerTest : public ::testing::Test {
    NiceMock<MockDraw> draw;
    NiceMock<MockTestSufficiency> test_sufficiency;
    NiceMock<MockTrimWires> trim_wires;
    random_wire_proposer<NiceMock<MockDraw>, NiceMock<MockTestSufficiency>, NiceMock<MockTrimWires>> sut{
        draw, test_sufficiency, trim_wires, 3};

    std::vector<node_id> candidates{10, 20, 30, 40};
    std::vector<node_id> current{20};
    std::vector<cut_row> rows;
    wire_request request{.candidates = &candidates, .current = &current, .rows = &rows, .reads_arguments = true};

    void SetUp() override {
        ON_CALL(test_sufficiency, test_sufficiency(_, _)).WillByDefault(Return(false));
        ON_CALL(trim_wires, trim_wires(_, _)).WillByDefault([](const wire_request&, const wires_t& wires) {
            return wires;
        });
    }
};

}

TEST_F(RandomWireProposerTest, CandidatesAreDrawnUntilTheySufficeThenTrimmedIntoTheOneProposal) {
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(2)).WillOnce(Return(0));
    EXPECT_CALL(test_sufficiency, test_sufficiency(Eq(request), wires_t{30})).WillOnce(Return(false));
    EXPECT_CALL(test_sufficiency, test_sufficiency(Eq(request), wires_t{30, 10})).WillOnce(Return(true));
    EXPECT_CALL(trim_wires, trim_wires(Eq(request), wires_t{30, 10})).WillOnce(Return(wires_t{10}));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{10}}));
}

TEST_F(RandomWireProposerTest, OneCandidateThatSufficesIsProposedAfterOneDraw) {
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(3));
    ON_CALL(test_sufficiency, test_sufficiency(_, wires_t{40})).WillByDefault(Return(true));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{40}}));
}

TEST_F(RandomWireProposerTest, EveryDrawIsBoundedByTheCandidatesCount) {
    StrictMock<MockDraw> strict_draw;
    random_wire_proposer<StrictMock<MockDraw>, NiceMock<MockTestSufficiency>, NiceMock<MockTrimWires>> proposer{
        strict_draw, test_sufficiency, trim_wires, 3};
    EXPECT_CALL(strict_draw, draw(4)).WillOnce(Return(0)).WillOnce(Return(1)).WillOnce(Return(2));
    proposer.propose_wires(request);
}

TEST_F(RandomWireProposerTest, TheSufficiencyIsTestedAfterEveryNewCandidateWithAllDrawnSoFar) {
    ON_CALL(draw, draw(4)).WillByDefault(Return(0));
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(1)).WillOnce(Return(3)).WillOnce(Return(0));
    InSequence order;
    EXPECT_CALL(test_sufficiency, test_sufficiency(_, wires_t{20})).WillOnce(Return(false));
    EXPECT_CALL(test_sufficiency, test_sufficiency(_, wires_t{20, 40})).WillOnce(Return(false));
    EXPECT_CALL(test_sufficiency, test_sufficiency(_, wires_t{20, 40, 10})).WillOnce(Return(false));
    sut.propose_wires(request);
}

TEST_F(RandomWireProposerTest, ACandidateDrawnAgainIsSkippedWithoutATest) {
    EXPECT_CALL(draw, draw(4))
        .WillOnce(Return(1))
        .WillOnce(Return(1))
        .WillOnce(Return(1))
        .WillOnce(Return(3))
        .WillOnce(Return(3))
        .WillOnce(Return(2));
    InSequence order;
    EXPECT_CALL(test_sufficiency, test_sufficiency(_, wires_t{20})).WillOnce(Return(false));
    EXPECT_CALL(test_sufficiency, test_sufficiency(_, wires_t{20, 40})).WillOnce(Return(false));
    EXPECT_CALL(test_sufficiency, test_sufficiency(_, wires_t{20, 40, 30})).WillOnce(Return(true));
    EXPECT_CALL(trim_wires, trim_wires(_, wires_t{20, 40, 30})).WillOnce(Return(wires_t{20, 30}));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{20, 30}}));
}

TEST_F(RandomWireProposerTest, NothingIsProposedWhenTheMostDrawnDoNotSuffice) {
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(0)).WillOnce(Return(1)).WillOnce(Return(2));
    EXPECT_CALL(test_sufficiency, test_sufficiency(_, _)).Times(3).WillRepeatedly(Return(false));
    EXPECT_CALL(trim_wires, trim_wires(_, _)).Times(0);
    EXPECT_TRUE(sut.propose_wires(request).empty());
}

TEST_F(RandomWireProposerTest, NoMoreThanTheMostDistinctCandidatesAreDrawnThoughSomeRepeat) {
    EXPECT_CALL(draw, draw(4))
        .WillOnce(Return(3))
        .WillOnce(Return(3))
        .WillOnce(Return(0))
        .WillOnce(Return(0))
        .WillOnce(Return(2));
    EXPECT_CALL(test_sufficiency, test_sufficiency(_, _)).Times(3).WillRepeatedly(Return(false));
    EXPECT_TRUE(sut.propose_wires(request).empty());
}

TEST_F(RandomWireProposerTest, NoMoreCandidatesThanThereAreAreDrawn) {
    random_wire_proposer<NiceMock<MockDraw>, NiceMock<MockTestSufficiency>, NiceMock<MockTrimWires>> proposer{
        draw, test_sufficiency, trim_wires, 10};
    candidates = {10, 20};
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1)).WillOnce(Return(1)).WillOnce(Return(0));
    EXPECT_CALL(test_sufficiency, test_sufficiency(_, _)).Times(2).WillRepeatedly(Return(false));
    EXPECT_TRUE(proposer.propose_wires(request).empty());
}

TEST_F(RandomWireProposerTest, EveryCandidateDrawnCanSufficeAtTheLastDraw) {
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(0)).WillOnce(Return(1)).WillOnce(Return(2));
    ON_CALL(test_sufficiency, test_sufficiency(_, wires_t{10, 20, 30})).WillByDefault(Return(true));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{10, 20, 30}}));
}

TEST_F(RandomWireProposerTest, NoCandidatesProposeNothingAndDrawNothing) {
    StrictMock<MockDraw> strict_draw;
    StrictMock<MockTestSufficiency> strict_test;
    StrictMock<MockTrimWires> strict_trim;
    random_wire_proposer<StrictMock<MockDraw>, StrictMock<MockTestSufficiency>, StrictMock<MockTrimWires>> proposer{
        strict_draw, strict_test, strict_trim, 3};
    candidates.clear();
    EXPECT_TRUE(proposer.propose_wires(request).empty());
}

TEST_F(RandomWireProposerTest, AMostOfNoneProposesNothingAndDrawsNothing) {
    StrictMock<MockDraw> strict_draw;
    StrictMock<MockTestSufficiency> strict_test;
    StrictMock<MockTrimWires> strict_trim;
    random_wire_proposer<StrictMock<MockDraw>, StrictMock<MockTestSufficiency>, StrictMock<MockTrimWires>> proposer{
        strict_draw, strict_test, strict_trim, 0};
    EXPECT_TRUE(proposer.propose_wires(request).empty());
}

TEST_F(RandomWireProposerTest, TheCurrentWiresAreIgnored) {
    current = {10, 20, 30, 40};
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(1));
    ON_CALL(test_sufficiency, test_sufficiency(_, wires_t{20})).WillByDefault(Return(true));
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{20}}));
}

TEST_F(RandomWireProposerTest, TheTrimmerIsHandedTheRequest) {
    EXPECT_CALL(draw, draw(4)).WillOnce(Return(0));
    ON_CALL(test_sufficiency, test_sufficiency(_, _)).WillByDefault(Return(true));
    EXPECT_CALL(trim_wires, trim_wires(_, wires_t{10})).WillOnce([this](const wire_request& passed, const wires_t&) {
        EXPECT_EQ(passed.candidates, &candidates);
        EXPECT_EQ(passed.current, &current);
        EXPECT_EQ(passed.rows, &rows);
        EXPECT_TRUE(passed.reads_arguments);
        return wires_t{10};
    });
    sut.propose_wires(request);
}

TEST_F(RandomWireProposerTest, TheDefaultMostDrawnIsSixteen) {
    random_wire_proposer<NiceMock<MockDraw>, NiceMock<MockTestSufficiency>, NiceMock<MockTrimWires>> proposer{
        draw, test_sufficiency, trim_wires};
    candidates.clear();
    for (node_id id = 0; id < 20; ++id) candidates.push_back(100 + id);
    size_t next = 0;
    ON_CALL(draw, draw(20)).WillByDefault([&next](size_t) { return next++; });
    EXPECT_CALL(test_sufficiency, test_sufficiency(_, _)).Times(16).WillRepeatedly(Return(false));
    EXPECT_TRUE(proposer.propose_wires(request).empty());
    EXPECT_EQ(next, k_core_default_max_drawn_wires);
    EXPECT_EQ(k_core_default_max_drawn_wires, 16u);
}
