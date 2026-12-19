#include <vector>
#include <gtest/gtest.h>
#include "proposers/keeping_wire_proposer.hpp"

namespace {

using proposals_t = std::vector<std::vector<node_id>>;

struct KeepingWireProposerTest : public ::testing::Test {
    keeping_wire_proposer sut;
    std::vector<node_id> candidates{3, 5, 7, 9};
    std::vector<node_id> current{7, 3};
    std::vector<cut_row> rows;
    wire_request request{.candidates = &candidates, .current = &current, .rows = &rows, .reads_arguments = false};
};

}

TEST_F(KeepingWireProposerTest, TheCutsCurrentWiresAreTheOneProposal) {
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{7, 3}}));
}

TEST_F(KeepingWireProposerTest, TheCandidatesAreIgnored) {
    candidates.clear();
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{7, 3}}));
}

TEST_F(KeepingWireProposerTest, ACutWithNoWiresProposesNoWiresOnce) {
    current.clear();
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{}}));
}

TEST_F(KeepingWireProposerTest, ACutThatReadsItsArgumentsStillProposesOnlyItsWires) {
    request.reads_arguments = true;
    EXPECT_EQ(sut.propose_wires(request), (proposals_t{{7, 3}}));
}

TEST_F(KeepingWireProposerTest, TheWiresProposedAreACopyOfTheCurrentOnesAsTheyStand) {
    const proposals_t proposed = sut.propose_wires(request);
    current.push_back(11);
    EXPECT_EQ(proposed, (proposals_t{{7, 3}}));
}
