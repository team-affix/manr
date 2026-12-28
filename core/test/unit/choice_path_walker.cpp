#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/choice_path_walker.hpp"

namespace {

using ::testing::NiceMock;
using ::testing::Return;

struct MockMixNumber {
    MOCK_METHOD(uint64_t, mix_number, (uint64_t), (const));
};

struct ChoicePathWalkerTest : public ::testing::Test {
    NiceMock<MockMixNumber> mix_number;
    choice_path_walker<NiceMock<MockMixNumber>> sut{mix_number};
};

}

TEST_F(ChoicePathWalkerTest, TheChildIsTheNodeMixedWithTheChoiceMixedFromOneAbove) {
    EXPECT_CALL(mix_number, mix_number(3)).WillOnce(Return(0b1100));
    EXPECT_CALL(mix_number, mix_number(0b1010 ^ 0b1100)).WillOnce(Return(77));
    EXPECT_EQ(sut.walk(0b1010, 2), 77u);
}
