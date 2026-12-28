#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/episode_ender.hpp"

namespace {

using ::testing::InSequence;
using ::testing::NiceMock;

struct MockTerminate {
    MOCK_METHOD(void, terminate, ());
};
struct MockClear {
    MOCK_METHOD(void, clear, ());
};

struct EpisodeEnderTest : public ::testing::Test {
    NiceMock<MockTerminate> terminate;
    NiceMock<MockClear> clear_sizes;
    episode_ender<NiceMock<MockTerminate>, NiceMock<MockClear>> sut{terminate, clear_sizes};
};

}

TEST_F(EpisodeEnderTest, TheSearchIsRewardedThenTheSizesAreForgotten) {
    InSequence order;
    EXPECT_CALL(terminate, terminate());
    EXPECT_CALL(clear_sizes, clear());
    sut.end_episode();
}
