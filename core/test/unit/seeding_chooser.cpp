#include <cstdint>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/seeding_chooser.hpp"

namespace {

using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

struct MockChoose {
    MOCK_METHOD(size_t, choose, (const choice_options&));
};
struct MockGetCurrentNode {
    MOCK_METHOD(uint64_t, get_current_node, (), (const));
};
struct MockSeedDraws {
    MOCK_METHOD(void, seed, (uint64_t));
};

struct SeedingChooserTest : public ::testing::Test {
    NiceMock<MockChoose> choose;
    NiceMock<MockGetCurrentNode> get_current_node;
    NiceMock<MockSeedDraws> seed_draws;
    seeding_chooser<NiceMock<MockChoose>, NiceMock<MockGetCurrentNode>, NiceMock<MockSeedDraws>> sut{
        choose, get_current_node, seed_draws};
};

}

TEST_F(SeedingChooserTest, TheChoiceIsMadeThenTheDrawsAreSeededWithTheNodeItLedTo) {
    const choice_options options{.count = 3, .weights = {}};
    InSequence order;
    EXPECT_CALL(choose, choose(options)).WillOnce(Return(2));
    EXPECT_CALL(get_current_node, get_current_node()).WillOnce(Return(41));
    EXPECT_CALL(seed_draws, seed(41));
    EXPECT_EQ(sut.choose(options), 2u);
}
