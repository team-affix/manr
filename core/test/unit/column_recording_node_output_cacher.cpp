#include <any>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/column_recording_node_output_cacher.hpp"

using ::testing::InSequence;
using ::testing::StrictMock;

namespace {

struct MockCacheNodeOutput {
    MOCK_METHOD(void, cache_node_output, (body_id, const node*, const std::any&));
};

struct MockAppendNodeOutput {
    MOCK_METHOD(void, append_node_output, (body_id, const node*, const std::any&));
};

MATCHER_P(HoldsInt, expected, "") {
    return std::any_cast<int>(arg) == expected;
}

struct ColumnRecordingNodeOutputCacherTest : public ::testing::Test {
    StrictMock<MockCacheNodeOutput> cache_node_output;
    StrictMock<MockAppendNodeOutput> append_node_output;
    column_recording_node_output_cacher<StrictMock<MockCacheNodeOutput>, StrictMock<MockAppendNodeOutput>> sut{
        cache_node_output, append_node_output};
    node x{.content = node::param{.index = 0}};
};

}

TEST_F(ColumnRecordingNodeOutputCacherTest, TheOutputIsCachedThenRecordedUnderItsBodyAndNode) {
    InSequence in_order;
    EXPECT_CALL(cache_node_output, cache_node_output(4, &x, HoldsInt(7)));
    EXPECT_CALL(append_node_output, append_node_output(4, &x, HoldsInt(7)));
    sut.cache_node_output(4, &x, std::any(7));
}
