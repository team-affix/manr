#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/rollout_chooser.hpp"

namespace {

using ::testing::NiceMock;
using ::testing::Return;

struct MockChoose {
    MOCK_METHOD(size_t, choose, (const choice_options&));
};

struct RolloutChooserTest : public ::testing::Test {
    NiceMock<MockChoose> choose;
    rollout_chooser<NiceMock<MockChoose>> sut{choose};
};

}

TEST_F(RolloutChooserTest, TheOptionsAreChosenByTheChooserHanded) {
    const choice_options options{.count = 3, .weights = {1, 0, 4}};
    EXPECT_CALL(choose, choose(options)).WillOnce(Return(2));
    EXPECT_EQ(sut.rollout_choose(options, options), 2u);
}
