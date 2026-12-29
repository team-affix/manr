#include <optional>
#include <utility>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/placed_cut_maker.hpp"

namespace {

using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockGetPlace {
    MOCK_METHOD((std::pair<expression*, node_id>), get_place, (), (const));
};
struct MockGrowCut {
    MOCK_METHOD(dag_cut, grow_cut, (expression&, node_id));
};

struct PlacedCutMakerTest : public ::testing::Test {
    NiceMock<MockGetPlace> get_place;
    NiceMock<MockGrowCut> grow_cut;
    placed_cut_maker<NiceMock<MockGetPlace>, NiceMock<MockGrowCut>> sut{get_place, grow_cut};
    expression model{.parameter_count = 0, .roots = {}, .nodes = {}};
    expression helper{.parameter_count = 1, .roots = {}, .nodes = {}};
};

}

TEST_F(PlacedCutMakerTest, TheCutIsGrownFromThePlaceOfTheMove) {
    const dag_cut grown{.cut = cut{.expression = &helper, .root = 7, .frontier = {}}, .usages = {}};
    ON_CALL(get_place, get_place()).WillByDefault(Return(std::pair<expression*, node_id>{&helper, 7}));
    EXPECT_CALL(grow_cut, grow_cut(Ref(helper), 7)).WillOnce(Return(grown));
    EXPECT_EQ(sut.make_cut(model), std::optional<dag_cut>(grown));
}
