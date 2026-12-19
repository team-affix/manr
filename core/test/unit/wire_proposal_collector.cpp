#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/wire_proposal_collector.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;

using proposals_t = std::vector<std::vector<node_id>>;

struct MockGetWireProposers {
    MOCK_METHOD(const std::vector<registered_wire_proposer>&, get_proposers, (), (const));
};

struct MockProposeWires {
    MOCK_METHOD(proposals_t, propose_wires, (const wire_request&));
};

// Three proposers are registered, first to third, each through `propose_registered`.
struct WireProposalCollectorTest : public ::testing::Test {
    NiceMock<MockGetWireProposers> get_proposers;
    wire_proposal_collector<NiceMock<MockGetWireProposers>> sut{get_proposers};

    NiceMock<MockProposeWires> first;
    NiceMock<MockProposeWires> second;
    NiceMock<MockProposeWires> third;
    std::vector<registered_wire_proposer> registered{register_proposer(first), register_proposer(second),
                                                     register_proposer(third)};

    std::vector<node_id> candidates{1, 2, 3};
    std::vector<node_id> current{2};
    std::vector<cut_row> rows;
    wire_request request{.candidates = &candidates, .current = &current, .rows = &rows, .reads_arguments = false};

    void SetUp() override {
        ON_CALL(get_proposers, get_proposers()).WillByDefault(ReturnRef(registered));
    }
    static proposals_t propose_registered(void* proposer, const wire_request& request) {
        return static_cast<NiceMock<MockProposeWires>*>(proposer)->propose_wires(request);
    }
    static registered_wire_proposer register_proposer(NiceMock<MockProposeWires>& proposer) {
        return registered_wire_proposer{.proposer = &proposer, .propose = &propose_registered};
    }
};

}

TEST_F(WireProposalCollectorTest, EveryProposersProposalIsCollectedInOrder) {
    ON_CALL(first, propose_wires(_)).WillByDefault(Return(proposals_t{{1}}));
    ON_CALL(second, propose_wires(_)).WillByDefault(Return(proposals_t{{2}}));
    ON_CALL(third, propose_wires(_)).WillByDefault(Return(proposals_t{{3}}));
    EXPECT_EQ(sut.collect_proposals(request), (proposals_t{{1}, {2}, {3}}));
}

TEST_F(WireProposalCollectorTest, EveryProposersListIsConcatenatedInRegistrationOrder) {
    ON_CALL(first, propose_wires(_)).WillByDefault(Return(proposals_t{{3, 1}, {2}}));
    ON_CALL(second, propose_wires(_)).WillByDefault(Return(proposals_t{}));
    ON_CALL(third, propose_wires(_)).WillByDefault(Return(proposals_t{{1, 2, 3}, {}, {2}}));
    EXPECT_EQ(sut.collect_proposals(request), (proposals_t{{3, 1}, {2}, {1, 2, 3}, {}, {2}}));
}

TEST_F(WireProposalCollectorTest, AProposerWithNoProposalAddsNothing) {
    ON_CALL(first, propose_wires(_)).WillByDefault(Return(proposals_t{{1}}));
    ON_CALL(third, propose_wires(_)).WillByDefault(Return(proposals_t{{3}}));
    EXPECT_EQ(sut.collect_proposals(request), (proposals_t{{1}, {3}}));
}

TEST_F(WireProposalCollectorTest, AnEmptySetOfWiresIsAProposalLikeAnyOther) {
    ON_CALL(second, propose_wires(_)).WillByDefault(Return(proposals_t{{}}));
    EXPECT_EQ(sut.collect_proposals(request), (proposals_t{{}}));
}

TEST_F(WireProposalCollectorTest, NoProposerRegisteredCollectsNothing) {
    const std::vector<registered_wire_proposer> none;
    ON_CALL(get_proposers, get_proposers()).WillByDefault(ReturnRef(none));
    EXPECT_TRUE(sut.collect_proposals(request).empty());
}

TEST_F(WireProposalCollectorTest, EveryProposerIsAskedOnceInRegistrationOrderWithTheRequest) {
    InSequence order;
    EXPECT_CALL(first, propose_wires(Eq(request))).WillOnce(Return(proposals_t{}));
    EXPECT_CALL(second, propose_wires(Eq(request))).WillOnce(Return(proposals_t{}));
    EXPECT_CALL(third, propose_wires(Eq(request))).WillOnce(Return(proposals_t{}));
    sut.collect_proposals(request);
}

TEST_F(WireProposalCollectorTest, TheRequestReachesEveryProposerByItsOwnPointers) {
    EXPECT_CALL(second, propose_wires(_)).WillOnce([this](const wire_request& passed) {
        EXPECT_EQ(passed.candidates, &candidates);
        EXPECT_EQ(passed.current, &current);
        EXPECT_EQ(passed.rows, &rows);
        EXPECT_FALSE(passed.reads_arguments);
        return proposals_t{};
    });
    sut.collect_proposals(request);
}

TEST_F(WireProposalCollectorTest, TheSameProposerRegisteredTwiceIsAskedTwice) {
    registered = {register_proposer(first), register_proposer(first)};
    EXPECT_CALL(first, propose_wires(_)).Times(2).WillRepeatedly(Return(proposals_t{{1}}));
    EXPECT_EQ(sut.collect_proposals(request), (proposals_t{{1}, {1}}));
}
