#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/wire_proposer_eraser.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

using proposals_t = std::vector<std::vector<node_id>>;

struct MockProposeWires {
    MOCK_METHOD(proposals_t, propose_wires, (const wire_request&));
};

struct WireProposerEraserTest : public ::testing::Test {
    StrictMock<MockProposeWires> proposer;
    wire_proposer_eraser<StrictMock<MockProposeWires>> sut;

    std::vector<node_id> candidates{2, 4};
    std::vector<node_id> current{4};
    std::vector<cut_row> rows;
    wire_request request{.candidates = &candidates, .current = &current, .rows = &rows, .reads_arguments = true};
};

}

TEST_F(WireProposerEraserTest, TheErasedProposerIsHeldByAddress) {
    const registered_wire_proposer erased = sut.erase_proposer(proposer);
    EXPECT_EQ(erased.proposer, static_cast<void*>(&proposer));
}

TEST_F(WireProposerEraserTest, TheRegisteredFunctionCallsTheOriginalsProposeWiresWithTheRequest) {
    const registered_wire_proposer erased = sut.erase_proposer(proposer);
    EXPECT_CALL(proposer, propose_wires(Eq(request))).WillOnce(Return(proposals_t{{2}, {4}}));
    EXPECT_EQ(erased.propose(erased.proposer, request), (proposals_t{{2}, {4}}));
}

TEST_F(WireProposerEraserTest, TheRegisteredFunctionPassesOnWhenTheOriginalProposesNothing) {
    const registered_wire_proposer erased = sut.erase_proposer(proposer);
    EXPECT_CALL(proposer, propose_wires(Eq(request))).WillOnce(Return(proposals_t{}));
    EXPECT_TRUE(erased.propose(erased.proposer, request).empty());
}

TEST_F(WireProposerEraserTest, TheRequestIsPassedOnByItsPointersUnchanged) {
    const registered_wire_proposer erased = sut.erase_proposer(proposer);
    EXPECT_CALL(proposer, propose_wires(_)).WillOnce([this](const wire_request& passed) {
        EXPECT_EQ(passed.candidates, &candidates);
        EXPECT_EQ(passed.current, &current);
        EXPECT_EQ(passed.rows, &rows);
        EXPECT_TRUE(passed.reads_arguments);
        return proposals_t{};
    });
    erased.propose(erased.proposer, request);
}

TEST_F(WireProposerEraserTest, TwoProposersOfOneTypeAreErasedToTheSameFunctionAndCallTheirOwn) {
    NiceMock<MockProposeWires> first;
    NiceMock<MockProposeWires> second;
    wire_proposer_eraser<NiceMock<MockProposeWires>> eraser;
    const registered_wire_proposer first_erased = eraser.erase_proposer(first);
    const registered_wire_proposer second_erased = eraser.erase_proposer(second);
    EXPECT_EQ(first_erased.propose, second_erased.propose);
    EXPECT_CALL(first, propose_wires).Times(0);
    EXPECT_CALL(second, propose_wires).WillOnce(Return(proposals_t{{4}}));
    EXPECT_EQ(second_erased.propose(second_erased.proposer, request), (proposals_t{{4}}));
}
