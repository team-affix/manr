#include <any>
#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/node_output_cache_stack.hpp"

namespace {

struct NodeOutputCacheStackTest : public ::testing::Test {
    node_output_cache_stack sut;
    node x{.content = node::param{.index = 0}};
    node y{.content = node::param{.index = 1}};
    const std::vector<std::any> no_arguments{};
};

}

TEST_F(NodeOutputCacheStackTest, ACachedOutputIsFoundInTheSameFrame) {
    sut.push_frame(0, no_arguments);
    sut.cache_node_output(0, &x, std::any(7));
    ASSERT_NE(sut.find_node_output(&x), nullptr);
    EXPECT_EQ(std::any_cast<int>(*sut.find_node_output(&x)), 7);
}

TEST_F(NodeOutputCacheStackTest, ANodeNeverCachedIsNotFound) {
    sut.push_frame(0, no_arguments);
    sut.cache_node_output(0, &x, std::any(7));
    EXPECT_EQ(sut.find_node_output(&y), nullptr);
}

TEST_F(NodeOutputCacheStackTest, AnInnerFrameDoesNotSeeTheOuterFramesOutputs) {
    sut.push_frame(0, no_arguments);
    sut.cache_node_output(0, &x, std::any(7));
    sut.push_frame(1, no_arguments);
    EXPECT_EQ(sut.find_node_output(&x), nullptr);
}

TEST_F(NodeOutputCacheStackTest, PoppingAnInnerFrameRestoresTheOuterOne) {
    sut.push_frame(0, no_arguments);
    sut.cache_node_output(0, &x, std::any(7));
    sut.push_frame(1, no_arguments);
    sut.cache_node_output(1, &x, std::any(9));
    sut.pop_frame();
    EXPECT_EQ(std::any_cast<int>(*sut.find_node_output(&x)), 7);
}

TEST_F(NodeOutputCacheStackTest, NothingIsKeptAfterAFrameIsPopped) {
    sut.push_frame(0, no_arguments);
    sut.cache_node_output(0, &x, std::any(7));
    sut.pop_frame();
    sut.push_frame(0, no_arguments);
    EXPECT_EQ(sut.find_node_output(&x), nullptr);
}

TEST_F(NodeOutputCacheStackTest, CachingANodeTwiceInOneFrameThrowsInDebug) {
    sut.push_frame(0, no_arguments);
    sut.cache_node_output(0, &x, std::any(7));
    EXPECT_THROW(sut.cache_node_output(0, &x, std::any(8)), std::logic_error);
}

TEST_F(NodeOutputCacheStackTest, UsingItWithNoOpenFrameThrowsInDebug) {
    EXPECT_THROW(sut.find_node_output(&x), std::logic_error);
    EXPECT_THROW(sut.cache_node_output(0, &x, std::any(7)), std::logic_error);
    EXPECT_THROW(sut.pop_frame(), std::logic_error);
}
