#include <cstddef>
#include <optional>
#include <utility>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_uniform_cut_maker.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using root_t = std::pair<expression*, node_id>;

struct MockGetNodeCount {
    MOCK_METHOD(size_t, get_node_count, ());
};
struct MockGetNode {
    MOCK_METHOD(root_t, get_node, (size_t));
};
struct MockChoose {
    MOCK_METHOD(size_t, choose, (const choice_options&));
};
struct MockGrowCut {
    MOCK_METHOD(dag_cut, grow_cut, (expression&, node_id));
};

struct DagUniformCutMakerTest : public ::testing::Test {
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockGetNode> get_node;
    NiceMock<MockChoose> choose;
    NiceMock<MockGrowCut> grow_cut;
    dag_uniform_cut_maker<NiceMock<MockGetNodeCount>, NiceMock<MockGetNode>, NiceMock<MockChoose>,
                          NiceMock<MockGrowCut>>
        sut{get_node_count, get_node, choose, grow_cut};
    expression model{.parameter_count = 0, .roots = {}, .nodes = {}};
    expression helper{.parameter_count = 1, .roots = {}, .nodes = {}};
};

}

TEST_F(DagUniformCutMakerTest, AModelWithNoListedNodeGivesNoCutAndChoosesNothing) {
    ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(0));
    EXPECT_CALL(choose, choose(_)).Times(0);
    EXPECT_CALL(grow_cut, grow_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.make_cut(model).has_value());
}

TEST_F(DagUniformCutMakerTest, TheRootIsChosenAmongTheListedNodesEveryOneAsLikely) {
    ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(5));
    ON_CALL(get_node, get_node(_)).WillByDefault(Return(root_t{&model, 1}));
    EXPECT_CALL(choose, choose(choice_options{.count = 5, .weights = {}})).WillOnce(Return(3));
    sut.make_cut(model);
}

TEST_F(DagUniformCutMakerTest, TheCutIsGrownFromTheChosenNodeInItsExpression) {
    const dag_cut grown{.cut = cut{.expression = &helper, .root = 7, .frontier = {8}}, .usages = {}};
    ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(5));
    ON_CALL(choose, choose(_)).WillByDefault(Return(3));
    EXPECT_CALL(get_node, get_node(3)).WillOnce(Return(root_t{&helper, 7}));
    EXPECT_CALL(grow_cut, grow_cut(Ref(helper), 7)).WillOnce(Return(grown));
    EXPECT_EQ(sut.make_cut(model), std::optional<dag_cut>(grown));
}
