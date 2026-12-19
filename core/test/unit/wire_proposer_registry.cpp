#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/wire_proposer_registry.hpp"

namespace {

int first_target;
int second_target;
int third_target;

struct WireProposerRegistryTest : public ::testing::Test {
    registered_wire_proposer first{.proposer = &first_target, .propose = nullptr};
    registered_wire_proposer second{.proposer = &second_target, .propose = nullptr};
    registered_wire_proposer third{.proposer = &third_target, .propose = nullptr};
};

}

TEST_F(WireProposerRegistryTest, AnEmptyRegistryHoldsNoProposer) {
    const wire_proposer_registry sut{{}};
    EXPECT_TRUE(sut.get_proposers().empty());
}

TEST_F(WireProposerRegistryTest, TheProposersItIsMadeWithAreKeptInOrder) {
    const wire_proposer_registry sut{{second, first}};
    EXPECT_EQ(sut.get_proposers(), (std::vector<registered_wire_proposer>{second, first}));
}

TEST_F(WireProposerRegistryTest, AddedProposersComeAfterThoseBeforeInTheOrderAdded) {
    wire_proposer_registry sut{{first}};
    sut.add_proposer(third);
    sut.add_proposer(second);
    EXPECT_EQ(sut.get_proposers(), (std::vector<registered_wire_proposer>{first, third, second}));
}

TEST_F(WireProposerRegistryTest, ProposersAddedToAnEmptyRegistryAreKeptInOrder) {
    wire_proposer_registry sut{{}};
    sut.add_proposer(second);
    sut.add_proposer(third);
    EXPECT_EQ(sut.get_proposers(), (std::vector<registered_wire_proposer>{second, third}));
}

TEST_F(WireProposerRegistryTest, TheSameProposerAddedTwiceIsKeptTwice) {
    wire_proposer_registry sut{{}};
    sut.add_proposer(first);
    sut.add_proposer(first);
    EXPECT_EQ(sut.get_proposers(), (std::vector<registered_wire_proposer>{first, first}));
}
