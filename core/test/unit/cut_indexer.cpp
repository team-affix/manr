#include <cstddef>
#include <deque>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_indexer.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::ReturnRef;

using cuts_t = std::deque<cut>;

struct MockGetCuts {
    MOCK_METHOD(const cuts_t&, get_cuts, (size_t), (const));
};
struct MockSetCuts {
    MOCK_METHOD(void, set_cuts, (size_t, cuts_t));
};

using indexer_t = cut_indexer<NiceMock<MockGetCuts>, NiceMock<MockSetCuts>>;

// An index of capacity 3 that keeps `kept` under every input count: by default `older` alone. The cut indexed is `indexed`.
struct CutIndexerTest : public ::testing::Test {
    NiceMock<MockGetCuts> get_cuts;
    NiceMock<MockSetCuts> set_cuts;
    indexer_t sut{get_cuts, set_cuts, 3};

    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    cut older{.expression = &model, .root = 1, .frontier = {}};
    cut oldest{.expression = &model, .root = 5, .frontier = {}};
    cut middle{.expression = &model, .root = 7, .frontier = {8}};
    cut indexed{.expression = &model, .root = 2, .frontier = {3}};
    cuts_t kept{older};

    void SetUp() override {
        ON_CALL(get_cuts, get_cuts(_)).WillByDefault(ReturnRef(kept));
    }
};

}

TEST_F(CutIndexerTest, TheDefaultCapacityIsTwoHundredAndFiftySix) {
    EXPECT_EQ(k_core_default_index_capacity, 256u);
}

TEST_F(CutIndexerTest, TheCutsWithAsManyInputsAreReadAndWrittenBackOnce) {
    InSequence order;
    EXPECT_CALL(get_cuts, get_cuts(2u)).WillOnce(ReturnRef(kept));
    EXPECT_CALL(set_cuts, set_cuts(2u, _)).Times(1);
    sut.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, TheCutIsPutBeforeTheCutsAlreadyKept) {
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{indexed, older})));
    sut.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, TheFirstCutWithSomeInputCountIsKeptAloneUnderIt) {
    const cuts_t none;
    EXPECT_CALL(get_cuts, get_cuts(1u)).WillOnce(ReturnRef(none));
    EXPECT_CALL(set_cuts, set_cuts(1u, (cuts_t{indexed})));
    sut.index_cut(1, indexed);
}

TEST_F(CutIndexerTest, ACutKeptAlreadyMovesToTheFrontAndIsKeptOnce) {
    kept = {older, indexed, oldest};
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{indexed, older, oldest})));
    sut.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, ACutKeptAlreadyAtTheFrontStaysThere) {
    kept = {indexed, older};
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{indexed, older})));
    sut.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, ACutDifferingOnlyInItsFrontierIsAnotherCut) {
    const cut wider{.expression = &model, .root = indexed.root, .frontier = {3, 4}};
    kept = {wider};
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{indexed, wider})));
    sut.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, AnIndexFilledToCapacityKeepsEveryCut) {
    kept = {older, middle};
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{indexed, older, middle})));
    sut.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, PastCapacityTheOldestCutIsDropped) {
    kept = {older, middle, oldest};
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{indexed, older, middle})));
    sut.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, AnIndexAlreadyPastCapacityIsCutBackToIt) {
    const cut extra{.expression = &model, .root = 9, .frontier = {}};
    kept = {older, middle, oldest, extra};
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{indexed, older, middle})));
    sut.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, ACutKeptAlreadyInAFullIndexDropsNothingElse) {
    kept = {older, middle, indexed};
    EXPECT_CALL(set_cuts, set_cuts(2u, (cuts_t{indexed, older, middle})));
    sut.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, TheDefaultCapacityIsUsedUnlessTheCallerSaysOtherwise) {
    indexer_t defaulted{get_cuts, set_cuts};
    kept.clear();
    for (size_t index = 0; index < k_core_default_index_capacity; ++index)
        kept.push_back(cut{.expression = &model, .root = 100 + index, .frontier = {}});
    cuts_t expected = kept;
    expected.push_front(indexed);
    expected.pop_back();
    EXPECT_CALL(set_cuts, set_cuts(2u, expected));
    defaulted.index_cut(2, indexed);
}

TEST_F(CutIndexerTest, BelowTheDefaultCapacityNothingIsDropped) {
    indexer_t defaulted{get_cuts, set_cuts};
    kept.clear();
    for (size_t index = 0; index + 1 < k_core_default_index_capacity; ++index)
        kept.push_back(cut{.expression = &model, .root = 100 + index, .frontier = {}});
    cuts_t expected = kept;
    expected.push_front(indexed);
    EXPECT_CALL(set_cuts, set_cuts(2u, expected));
    defaulted.index_cut(2, indexed);
}
