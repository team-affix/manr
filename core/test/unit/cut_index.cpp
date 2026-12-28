#include <deque>
#include <gtest/gtest.h>
#include "infrastructure/cut_index.hpp"
#include "value_objects/expression.hpp"

namespace {

using cuts_t = std::deque<wired_cut>;

// Three entries of one expression, told apart by their roots or wirings, kept under one or two inputs.
struct CutIndexTest : public ::testing::Test {
    cut_index sut;

    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    wired_cut first{.cut = {.expression = &model, .root = 1, .frontier = {}}, .wiring = {0}};
    wired_cut second{.cut = {.expression = &model, .root = 2, .frontier = {3}}, .wiring = {0, 1}};
    wired_cut third{.cut = {.expression = &model, .root = 4, .frontier = {5, 6}}, .wiring = {1, 0}};
};

}

TEST_F(CutIndexTest, ANewIndexKeepsNothing) {
    EXPECT_TRUE(sut.get_cuts(0).empty());
    EXPECT_TRUE(sut.get_cuts(1).empty());
    EXPECT_TRUE(sut.get_cuts(2).empty());
}

TEST_F(CutIndexTest, CutsSetUnderAnInputCountAreGotBackInOrder) {
    sut.set_cuts(2, {second, first});
    EXPECT_EQ(sut.get_cuts(2), (cuts_t{second, first}));
}

TEST_F(CutIndexTest, CutsUnderOneInputCountAreNotUnderAnother) {
    sut.set_cuts(1, {first});
    EXPECT_TRUE(sut.get_cuts(2).empty());
    EXPECT_TRUE(sut.get_cuts(0).empty());
}

TEST_F(CutIndexTest, EachInputCountKeepsItsOwnCuts) {
    sut.set_cuts(1, {first, second});
    sut.set_cuts(2, {third});
    EXPECT_EQ(sut.get_cuts(1), (cuts_t{first, second}));
    EXPECT_EQ(sut.get_cuts(2), (cuts_t{third}));
}

TEST_F(CutIndexTest, SettingAnInputCountAgainReplacesItsCuts) {
    sut.set_cuts(1, {first, second});
    sut.set_cuts(2, {third});
    sut.set_cuts(1, {third});
    EXPECT_EQ(sut.get_cuts(1), (cuts_t{third}));
    EXPECT_EQ(sut.get_cuts(2), (cuts_t{third}));
}

TEST_F(CutIndexTest, SettingNoCutsEmptiesOnlyThatInputCount) {
    sut.set_cuts(1, {first, second});
    sut.set_cuts(2, {third});
    sut.set_cuts(1, {});
    EXPECT_TRUE(sut.get_cuts(1).empty());
    EXPECT_EQ(sut.get_cuts(2), (cuts_t{third}));
}

TEST_F(CutIndexTest, SettingNoCutsUnderAnInputCountNeverSetLeavesTheOthers) {
    sut.set_cuts(2, {third});
    sut.set_cuts(1, {});
    EXPECT_TRUE(sut.get_cuts(1).empty());
    EXPECT_EQ(sut.get_cuts(2), (cuts_t{third}));
}

TEST_F(CutIndexTest, AnInputCountEmptiedIsKeptAgainWhenSet) {
    sut.set_cuts(1, {first});
    sut.set_cuts(1, {});
    sut.set_cuts(1, {second});
    EXPECT_EQ(sut.get_cuts(1), (cuts_t{second}));
}

TEST_F(CutIndexTest, EntriesOfOneCutWithDifferentWiringsAreKeptApartInOrder) {
    const wired_cut swapped{.cut = second.cut, .wiring = {1, 0}};
    sut.set_cuts(2, {swapped, second});
    EXPECT_EQ(sut.get_cuts(2), (cuts_t{swapped, second}));
}

TEST_F(CutIndexTest, AClearedIndexKeepsNothing) {
    sut.set_cuts(1, {first});
    sut.set_cuts(2, {second, third});
    sut.clear();
    EXPECT_TRUE(sut.get_cuts(1).empty());
    EXPECT_TRUE(sut.get_cuts(2).empty());
}
