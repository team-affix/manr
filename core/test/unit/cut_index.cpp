#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/cut_index.hpp"
#include "value_objects/expression.hpp"

namespace {

using cuts_t = std::vector<cut>;
using table_t = std::vector<bool>;

// Two tables and three cuts of one expression, told apart by their roots.
struct CutIndexTest : public ::testing::Test {
    cut_index sut;

    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    table_t identity{false, true};
    table_t both{false, false, false, true};
    cut first{.expression = &model, .root = 1, .frontier = {}};
    cut second{.expression = &model, .root = 2, .frontier = {3}};
    cut third{.expression = &model, .root = 4, .frontier = {5, 6}};
};

}

TEST_F(CutIndexTest, ANewIndexKeepsNothing) {
    EXPECT_TRUE(sut.get_cuts(identity).empty());
    EXPECT_EQ(sut.get_cut_count(), 0u);
}

TEST_F(CutIndexTest, CutsSetUnderATableAreGotBackInOrder) {
    sut.set_cuts(identity, {second, first});
    EXPECT_EQ(sut.get_cuts(identity), (cuts_t{second, first}));
    EXPECT_EQ(sut.get_cut_count(), 2u);
}

TEST_F(CutIndexTest, CutsUnderOneTableAreNotUnderAnother) {
    sut.set_cuts(identity, {first});
    EXPECT_TRUE(sut.get_cuts(both).empty());
}

TEST_F(CutIndexTest, TheCountIsOverEveryTable) {
    sut.set_cuts(identity, {first, second});
    sut.set_cuts(both, {third});
    EXPECT_EQ(sut.get_cut_count(), 3u);
    EXPECT_EQ(sut.get_cuts(both), (cuts_t{third}));
}

TEST_F(CutIndexTest, SettingATableAgainReplacesItsCutsAndTheCount) {
    sut.set_cuts(identity, {first, second});
    sut.set_cuts(both, {third});
    sut.set_cuts(identity, {third});
    EXPECT_EQ(sut.get_cuts(identity), (cuts_t{third}));
    EXPECT_EQ(sut.get_cut_count(), 2u);
}

TEST_F(CutIndexTest, SettingNoCutsEmptiesATable) {
    sut.set_cuts(identity, {first, second});
    sut.set_cuts(both, {third});
    sut.set_cuts(identity, {});
    EXPECT_TRUE(sut.get_cuts(identity).empty());
    EXPECT_EQ(sut.get_cut_count(), 1u);
}

TEST_F(CutIndexTest, SettingNoCutsUnderATableNeverSetKeepsTheCount) {
    sut.set_cuts(both, {third});
    sut.set_cuts(identity, {});
    EXPECT_EQ(sut.get_cut_count(), 1u);
}

TEST_F(CutIndexTest, ClearingEmptiesEveryTable) {
    sut.set_cuts(identity, {first, second});
    sut.set_cuts(both, {third});
    sut.clear_cuts();
    EXPECT_TRUE(sut.get_cuts(identity).empty());
    EXPECT_TRUE(sut.get_cuts(both).empty());
    EXPECT_EQ(sut.get_cut_count(), 0u);
}

TEST_F(CutIndexTest, ACutIsKeptAgainAfterClearing) {
    sut.set_cuts(identity, {first});
    sut.clear_cuts();
    sut.set_cuts(identity, {second});
    EXPECT_EQ(sut.get_cuts(identity), (cuts_t{second}));
    EXPECT_EQ(sut.get_cut_count(), 1u);
}
