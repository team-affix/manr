#include <set>
#include <gtest/gtest.h>
#include "infrastructure/hole_collector.hpp"

namespace {

struct HoleCollectorTest : ::testing::Test {
    hole_collector collector{};
    expr leaf{expr::functor{0, {}}};
    expr hole0{expr::var{0}};
    expr hole2{expr::var{2}};
    std::set<uint32_t> holes{};
};

}

TEST_F(HoleCollectorTest, AnExpressionWithoutHolesAddsNone) {
    const expr pair{expr::functor{1, {&leaf, &leaf}}};
    collector.collect_holes(&pair, holes);
    EXPECT_TRUE(holes.empty());
}

TEST_F(HoleCollectorTest, EveryHoleAtAnyDepthIsCollectedOnce) {
    const expr inner{expr::functor{1, {&hole2, &leaf}}};
    const expr outer{expr::functor{2, {&inner, &hole0, &hole2}}};
    collector.collect_holes(&outer, holes);
    EXPECT_EQ(holes, (std::set<uint32_t>{0, 2}));
}

TEST_F(HoleCollectorTest, HolesAlreadyCollectedAreKept) {
    holes.insert(5);
    collector.collect_holes(&hole0, holes);
    EXPECT_EQ(holes, (std::set<uint32_t>{0, 5}));
}
