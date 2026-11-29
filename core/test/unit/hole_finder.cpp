#include <gtest/gtest.h>
#include "infrastructure/hole_finder.hpp"

namespace {

struct HoleFinderTest : ::testing::Test {
    hole_finder finder{};
    expr leaf{expr::functor{0, {}}};
    expr hole0{expr::var{0}};
    expr hole1{expr::var{1}};
};

}

TEST_F(HoleFinderTest, AnExpressionWithoutHolesHasNone) {
    const expr pair{expr::functor{1, {&leaf, &leaf}}};
    EXPECT_EQ(finder.find_hole(&pair), nullptr);
}

TEST_F(HoleFinderTest, AHoleIsItsOwnHole) {
    EXPECT_EQ(finder.find_hole(&hole1), &std::get<expr::var>(hole1.content));
}

TEST_F(HoleFinderTest, TheFirstHoleInPreorderIsFound) {
    const expr inner{expr::functor{1, {&leaf, &hole1}}};
    const expr outer{expr::functor{2, {&inner, &hole0}}};
    EXPECT_EQ(finder.find_hole(&outer), &std::get<expr::var>(hole1.content));
}
