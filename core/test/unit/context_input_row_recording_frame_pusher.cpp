#include <any>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/context_input_row_recording_frame_pusher.hpp"

using ::testing::InSequence;
using ::testing::StrictMock;

namespace {

struct MockAppendContextInputRow {
    MOCK_METHOD(void, append_context_input_row, (body_id, const std::vector<std::any>&));
};

struct MockPushFrame {
    MOCK_METHOD(void, push_frame, (body_id, const std::vector<std::any>&));
};

MATCHER_P2(HoldsInts, first, second, "") {
    return arg.size() == 2 && std::any_cast<int>(arg[0]) == first && std::any_cast<int>(arg[1]) == second;
}

struct ContextInputRowRecordingFramePusherTest : public ::testing::Test {
    StrictMock<MockAppendContextInputRow> append_context_input_row;
    StrictMock<MockPushFrame> push_frame;
    context_input_row_recording_frame_pusher<StrictMock<MockAppendContextInputRow>, StrictMock<MockPushFrame>> sut{
        append_context_input_row, push_frame};
};

}

TEST_F(ContextInputRowRecordingFramePusherTest, TheArgumentsAreRecordedThenTheFrameIsPushed) {
    InSequence in_order;
    EXPECT_CALL(append_context_input_row, append_context_input_row(3, HoldsInts(2, 5)));
    EXPECT_CALL(push_frame, push_frame(3, HoldsInts(2, 5)));
    sut.push_frame(3, {std::any(2), std::any(5)});
}
