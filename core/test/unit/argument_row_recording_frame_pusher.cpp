#include <any>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/argument_row_recording_frame_pusher.hpp"

using ::testing::InSequence;
using ::testing::StrictMock;

namespace {

struct MockRecordArguments {
    MOCK_METHOD(void, record_arguments, (body_id, const std::vector<std::any>&));
};

struct MockPushFrame {
    MOCK_METHOD(void, push_frame, (body_id, const std::vector<std::any>&));
};

MATCHER_P2(HoldsInts, first, second, "") {
    return arg.size() == 2 && std::any_cast<int>(arg[0]) == first && std::any_cast<int>(arg[1]) == second;
}

struct ArgumentRowRecordingFramePusherTest : public ::testing::Test {
    StrictMock<MockRecordArguments> record_arguments;
    StrictMock<MockPushFrame> push_frame;
    argument_row_recording_frame_pusher<StrictMock<MockRecordArguments>, StrictMock<MockPushFrame>> sut{
        record_arguments, push_frame};
};

}

TEST_F(ArgumentRowRecordingFramePusherTest, TheArgumentsAreRecordedThenTheFrameIsPushed) {
    InSequence in_order;
    EXPECT_CALL(record_arguments, record_arguments(3, HoldsInts(2, 5)));
    EXPECT_CALL(push_frame, push_frame(3, HoldsInts(2, 5)));
    sut.push_frame(3, {std::any(2), std::any(5)});
}
