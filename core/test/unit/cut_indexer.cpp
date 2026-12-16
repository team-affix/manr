#include <algorithm>
#include <cstddef>
#include <deque>
#include <random>
#include <set>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_indexer.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::InSequence;
using ::testing::Invoke;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::ReturnRef;
using ::testing::SaveArg;

using cuts_t = std::deque<wired_cut>;
using wiring_t = std::vector<size_t>;

struct MockGetCuts {
    MOCK_METHOD(const cuts_t&, get_cuts, (size_t), (const));
};
struct MockSetCuts {
    MOCK_METHOD(void, set_cuts, (size_t, cuts_t));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

using indexer_t = cut_indexer<NiceMock<MockGetCuts>, NiceMock<MockSetCuts>, NiceMock<MockDraw>>;

// An index of capacity 10 entries, keeping at most 6 wirings of one cut, that keeps `kept` under every input count: by
// default one entry of `older`. The cut indexed is `indexed`.
struct CutIndexerTest : public ::testing::Test {
    NiceMock<MockGetCuts> get_cuts;
    NiceMock<MockSetCuts> set_cuts;
    NiceMock<MockDraw> draw;
    indexer_t sut{get_cuts, set_cuts, draw, 10, 6};

    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    cut older{.expression = &model, .root = 1, .frontier = {}};
    cut indexed{.expression = &model, .root = 2, .frontier = {3}};
    wired_cut older_entry{.cut = older, .wiring = {0, 1}};
    cuts_t kept{older_entry};

    void SetUp() override {
        ON_CALL(get_cuts, get_cuts(_)).WillByDefault(ReturnRef(kept));
    }

    wired_cut entry(const wiring_t& wiring) {
        return wired_cut{.cut = indexed, .wiring = wiring};
    }

    // Entries of distinct other cuts, oldest last, each wired in order over `input_count` inputs.
    cuts_t others(size_t count, size_t input_count) {
        cuts_t made;
        wiring_t in_order(input_count);
        for (size_t input = 0; input < input_count; ++input)
            in_order[input] = input;
        for (size_t index = 0; index < count; ++index)
            made.push_back(wired_cut{.cut = {.expression = &model, .root = 100 + index, .frontier = {}},
                                     .wiring = in_order});
        return made;
    }

    // One Fisher–Yates shuffle of four inputs: the places drawn for places 4, 3 and 2, in that order.
    void expect_shuffle(size_t fourth, size_t third, size_t second) {
        EXPECT_CALL(draw, draw(4u)).WillOnce(Return(fourth)).RetiresOnSaturation();
        EXPECT_CALL(draw, draw(3u)).WillOnce(Return(third)).RetiresOnSaturation();
        EXPECT_CALL(draw, draw(2u)).WillOnce(Return(second)).RetiresOnSaturation();
    }
};

}

TEST_F(CutIndexerTest, TheDefaultCapacityIsFourThousandAndNinetySixEntries) {
    EXPECT_EQ(k_core_default_index_capacity, 4096u);
}

TEST_F(CutIndexerTest, TheDefaultMostWiringsKeptIsAHundred) {
    EXPECT_EQ(k_core_default_max_kept_wirings, 100u);
}

TEST_F(CutIndexerTest, TheEntriesWithAsManyInputsAreReadAndWrittenBackOnce) {
    InSequence order;
    EXPECT_CALL(get_cuts, get_cuts(2u)).WillOnce(ReturnRef(kept));
    EXPECT_CALL(set_cuts, set_cuts(2u, _)).Times(1);
    sut.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, ACutOfOneInputIsKeptOnceWiredInOrderBeforeTheEntriesAlreadyKept) {
    EXPECT_CALL(set_cuts, set_cuts(1u, (cuts_t{entry({0}), older_entry})));
    sut.index_cut(1, indexed);
}

TEST_F(CutIndexerTest, ACutOfNoInputsIsKeptOnceWithAnEmptyWiring) {
    EXPECT_CALL(set_cuts, set_cuts(0u, (cuts_t{entry({}), older_entry})));
    sut.index_cut(0, indexed);
}

TEST_F(CutIndexerTest, TheFirstCutWithSomeInputCountIsKeptAloneUnderIt) {
    const cuts_t none;
    EXPECT_CALL(get_cuts, get_cuts(1u)).WillOnce(ReturnRef(none));
    EXPECT_CALL(set_cuts, set_cuts(1u, (cuts_t{entry({0})})));
    sut.index_cut(1, indexed);
}

TEST_F(CutIndexerTest, ACutOfTwoInputsIsKeptWiredBothWaysTheInputsInOrderFrontmost) {
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{entry({0, 1}), entry({1, 0}), older_entry})));
    sut.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, WhenEveryWiringFitsEachIsKeptInLexicographicOrderWithoutDrawing) {
    EXPECT_CALL(draw, draw(_)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(3u, (cuts_t{entry({0, 1, 2}), entry({0, 2, 1}), entry({1, 0, 2}),
                                               entry({1, 2, 0}), entry({2, 0, 1}), entry({2, 1, 0}),
                                               older_entry})));
    sut.index_cut(3, indexed);
}

TEST_F(CutIndexerTest, WhenTooManyWiringsTheInputsInOrderComeFirstThenDistinctDrawnOnesUpToTheMost) {
    // Whether a shuffle is drawn past the most is left to NoShuffleIsDrawnOnceTheMostIsKept.
    EXPECT_CALL(draw, draw(_)).Times(AnyNumber());
    {
        InSequence order;
        expect_shuffle(0, 2, 1);   // 3 1 2 0
        expect_shuffle(3, 2, 1);   // 0 1 2 3, the inputs in order again: skipped
        expect_shuffle(3, 2, 0);   // 1 0 2 3
        expect_shuffle(0, 2, 1);   // 3 1 2 0 again: skipped
        expect_shuffle(3, 0, 1);   // 2 1 0 3
        expect_shuffle(1, 2, 1);   // 0 3 2 1
        expect_shuffle(2, 2, 1);   // 0 1 3 2
    }
    EXPECT_CALL(set_cuts, set_cuts(4u, (cuts_t{entry({0, 1, 2, 3}), entry({3, 1, 2, 0}), entry({1, 0, 2, 3}),
                                               entry({2, 1, 0, 3}), entry({0, 3, 2, 1}), entry({0, 1, 3, 2}),
                                               older_entry})));
    sut.index_cut(4, indexed);
}

TEST_F(CutIndexerTest, EveryWiringIsKeptWhenThereAreExactlyTheMost) {
    indexer_t exact{get_cuts, set_cuts, draw, 10, 2};
    EXPECT_CALL(draw, draw(_)).Times(0);
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{entry({0, 1}), entry({1, 0}), older_entry})));
    exact.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, AMostOfOneWiringKeepsOnlyTheInputsInOrder) {
    indexer_t single{get_cuts, set_cuts, draw, 10, 1};
    EXPECT_CALL(set_cuts, set_cuts(3u, (cuts_t{entry({0, 1, 2}), older_entry})));
    single.index_cut(3, indexed);
}

TEST_F(CutIndexerTest, NoShuffleIsDrawnOnceTheMostIsKept) {
    // With a most of one, the inputs in order are all that is kept: nothing needs drawing.
    indexer_t single{get_cuts, set_cuts, draw, 10, 1};
    EXPECT_CALL(draw, draw(_)).Times(0);
    single.index_cut(3, indexed);
}

TEST_F(CutIndexerTest, ReindexingACutReplacesAllItsEntriesAndLeavesTheOthersInOrder) {
    const wired_cut middle{.cut = {.expression = &model, .root = 7, .frontier = {8}}, .wiring = {1, 0}};
    kept = {entry({1, 0}), older_entry, entry({0, 1}), middle};
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{entry({0, 1}), entry({1, 0}), older_entry, middle})));
    sut.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, ACutDifferingOnlyInItsFrontierIsAnotherCut) {
    const wired_cut wider{.cut = {.expression = &model, .root = indexed.root, .frontier = {3, 4}}, .wiring = {0}};
    kept = {wider};
    EXPECT_CALL(set_cuts, set_cuts(1u, (cuts_t{entry({0}), wider})));
    sut.index_cut(1, indexed);
}

TEST_F(CutIndexerTest, TheCapacityCountsEntriesNotCuts) {
    kept = others(5, 3);
    cuts_t expected{entry({0, 1, 2}), entry({0, 2, 1}), entry({1, 0, 2}),
                    entry({1, 2, 0}), entry({2, 0, 1}), entry({2, 1, 0})};
    for (size_t index = 0; index < 4; ++index)
        expected.push_back(kept[index]);
    EXPECT_CALL(set_cuts, set_cuts(3u, expected));
    sut.index_cut(3, indexed);
}

TEST_F(CutIndexerTest, AnIndexFilledToCapacityKeepsEveryEntry) {
    kept = others(8, 2);
    cuts_t expected = kept;
    expected.push_front(entry({1, 0}));
    expected.push_front(entry({0, 1}));
    EXPECT_CALL(set_cuts, set_cuts(2u, expected));
    sut.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, ACutWithMoreWiringsThanTheCapacityKeepsOnlyItsFrontmostOnes) {
    indexer_t small{get_cuts, set_cuts, draw, 4, 6};
    EXPECT_CALL(set_cuts, set_cuts(3u, (cuts_t{entry({0, 1, 2}), entry({0, 2, 1}), entry({1, 0, 2}),
                                               entry({1, 2, 0})})));
    small.index_cut(3, indexed);
}

TEST_F(CutIndexerTest, AnIndexAlreadyPastCapacityIsCutBackToIt) {
    kept = others(12, 1);
    cuts_t expected{entry({0})};
    for (size_t index = 0; index < 9; ++index)
        expected.push_back(kept[index]);
    EXPECT_CALL(set_cuts, set_cuts(1u, expected));
    sut.index_cut(1, indexed);
}

TEST_F(CutIndexerTest, ACutKeptAlreadyInAFullIndexDropsNothingElse) {
    kept = others(8, 2);
    kept.push_back(entry({1, 0}));
    kept.push_back(entry({0, 1}));
    cuts_t expected = others(8, 2);
    expected.push_front(entry({1, 0}));
    expected.push_front(entry({0, 1}));
    EXPECT_CALL(set_cuts, set_cuts(2u, expected));
    sut.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, TheDefaultCapacityIsUsedUnlessTheCallerSaysOtherwise) {
    indexer_t defaulted{get_cuts, set_cuts, draw};
    kept = others(k_core_default_index_capacity, 1);
    cuts_t expected = kept;
    expected.push_front(entry({0}));
    expected.pop_back();
    EXPECT_CALL(set_cuts, set_cuts(1u, expected));
    defaulted.index_cut(1, indexed);
}

TEST_F(CutIndexerTest, BelowTheDefaultCapacityNothingIsDropped) {
    indexer_t defaulted{get_cuts, set_cuts, draw};
    kept = others(k_core_default_index_capacity - 1, 1);
    cuts_t expected = kept;
    expected.push_front(entry({0}));
    EXPECT_CALL(set_cuts, set_cuts(1u, expected));
    defaulted.index_cut(1, indexed);
}

TEST_F(CutIndexerTest, UnderTheDefaultMostEveryWiringOfFourInputsIsKeptWithoutDrawing) {
    indexer_t defaulted{get_cuts, set_cuts, draw};
    kept.clear();
    EXPECT_CALL(draw, draw(_)).Times(0);
    cuts_t written;
    EXPECT_CALL(set_cuts, set_cuts(4u, _)).WillOnce(SaveArg<1>(&written));
    defaulted.index_cut(4, indexed);
    cuts_t expected;
    wiring_t wiring{0, 1, 2, 3};
    do expected.push_back(entry(wiring));
    while (std::next_permutation(wiring.begin(), wiring.end()));
    EXPECT_EQ(written.size(), 24u);
    EXPECT_EQ(written, expected);
}

TEST_F(CutIndexerTest, PastTheDefaultMostAHundredDistinctWiringsOfFiveInputsAreKeptTheInputsInOrderFirst) {
    indexer_t defaulted{get_cuts, set_cuts, draw};
    kept.clear();
    std::mt19937_64 engine(7);
    ON_CALL(draw, draw(_)).WillByDefault(Invoke([&engine](size_t bound) {
        return std::uniform_int_distribution<size_t>(0, bound - 1)(engine);
    }));
    cuts_t written;
    EXPECT_CALL(set_cuts, set_cuts(5u, _)).WillOnce(SaveArg<1>(&written));
    defaulted.index_cut(5, indexed);
    ASSERT_EQ(written.size(), k_core_default_max_kept_wirings);
    EXPECT_EQ(written.front(), entry({0, 1, 2, 3, 4}));
    std::set<wiring_t> distinct;
    for (const wired_cut& written_entry : written) {
        EXPECT_EQ(written_entry.cut, indexed);
        wiring_t sorted = written_entry.wiring;
        std::sort(sorted.begin(), sorted.end());
        EXPECT_EQ(sorted, (wiring_t{0, 1, 2, 3, 4}));
        distinct.insert(written_entry.wiring);
    }
    EXPECT_EQ(distinct.size(), k_core_default_max_kept_wirings);
}
