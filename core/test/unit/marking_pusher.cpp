#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/marking_pusher.hpp"

namespace {

using ::testing::InSequence;
using ::testing::NiceMock;

struct MockPushNode {
    MOCK_METHOD(void, push, (const uint64_t&));
};
struct MockMarkNode {
    MOCK_METHOD(void, mark_node, (uint64_t));
};

struct MarkingPusherTest : public ::testing::Test {
    NiceMock<MockPushNode> push_node;
    NiceMock<MockMarkNode> mark_node;
    marking_pusher<NiceMock<MockPushNode>, NiceMock<MockMarkNode>> sut{push_node, mark_node};
};

}

TEST_F(MarkingPusherTest, TheNodeIsPushedThenMarked) {
    InSequence order;
    EXPECT_CALL(push_node, push(9));
    EXPECT_CALL(mark_node, mark_node(9));
    sut.push(9);
}
