#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/size_counter.hpp"

namespace {

using ::testing::_;
using ::testing::IsEmpty;
using ::testing::Ref;
using ::testing::Return;

struct MockFindExpressions {
    MOCK_METHOD(std::vector<expression*>, find_expressions, (expression&, const std::vector<node_id>&), (const));
};

// The model has three nodes and reaches a helper of two.
struct SizeCounterTest : public ::testing::Test {
    MockFindExpressions find_expressions;
    size_counter<MockFindExpressions> sut{find_expressions};

    expression model{.parameter_types = {nullptr},
                     .root = 1,
                     .nodes = {{1, node{.content = node::param{.index = 0}}},
                               {2, node{.content = node::param{.index = 0}}},
                               {3, node{.content = node::param{.index = 0}}}}};
    expression helper{.parameter_types = {nullptr},
                      .root = 10,
                      .nodes = {{10, node{.content = node::param{.index = 0}}},
                                {11, node{.content = node::param{.index = 0}}}}};
};

}

TEST_F(SizeCounterTest, TheSizeIsTheNodesOfEveryExpressionFound) {
    EXPECT_CALL(find_expressions, find_expressions(Ref(model), IsEmpty()))
        .WillOnce(Return(std::vector<expression*>{&model, &helper}));
    EXPECT_EQ(sut.count_size(model), 5u);
}

TEST_F(SizeCounterTest, AModelReachingNothingCountsOnlyItsOwnNodes) {
    EXPECT_CALL(find_expressions, find_expressions(_, _)).WillOnce(Return(std::vector<expression*>{&model}));
    EXPECT_EQ(sut.count_size(model), 3u);
}
