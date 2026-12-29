#include <optional>
#include <utility>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_random_cut_maker.hpp"

namespace {

using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using root_t = std::optional<std::pair<expression*, node_id>>;

struct MockChooseRoot {
    MOCK_METHOD(root_t, choose_root, ());
};
struct MockGrowCut {
    MOCK_METHOD(dag_cut, grow_cut, (expression&, node_id));
};

struct DagRandomCutMakerTest : public ::testing::Test {
    NiceMock<MockChooseRoot> choose_root;
    NiceMock<MockGrowCut> grow_cut;
    dag_random_cut_maker<NiceMock<MockChooseRoot>, NiceMock<MockGrowCut>> sut{choose_root, grow_cut};
    expression model{.parameter_count = 0, .roots = {}, .nodes = {}};
    expression helper{.parameter_count = 1, .roots = {}, .nodes = {}};
};

}

TEST_F(DagRandomCutMakerTest, NoRootGivesNoCut) {
    ON_CALL(choose_root, choose_root()).WillByDefault(Return(root_t()));
    EXPECT_FALSE(sut.make_cut(model).has_value());
}

TEST_F(DagRandomCutMakerTest, TheCutIsGrownFromTheChosenRootInItsExpression) {
    const dag_cut grown{.cut = cut{.expression = &helper, .root = 7, .frontier = {8}}, .usages = {}};
    ON_CALL(choose_root, choose_root()).WillByDefault(Return(root_t({&helper, 7})));
    EXPECT_CALL(grow_cut, grow_cut(Ref(helper), 7)).WillOnce(Return(grown));
    EXPECT_EQ(sut.make_cut(model), std::optional<dag_cut>(grown));
}
