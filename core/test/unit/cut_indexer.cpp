#include <cstddef>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_indexer.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

using cuts_t = std::vector<cut>;
using table_t = std::vector<bool>;

struct MockGetCutCount {
    MOCK_METHOD(size_t, get_cut_count, (), (const));
};
struct MockClearCuts {
    MOCK_METHOD(void, clear_cuts, ());
};
struct MockGetCuts {
    MOCK_METHOD(cuts_t, get_cuts, (const table_t&), (const));
};
struct MockSetCuts {
    MOCK_METHOD(void, set_cuts, (const table_t&, cuts_t));
};

using indexer_t = cut_indexer<NiceMock<MockGetCutCount>, NiceMock<MockClearCuts>, NiceMock<MockGetCuts>,
                              NiceMock<MockSetCuts>>;

// An index of capacity 3 that keeps `kept_count` cuts, `older` among them under the fingerprint's table.
struct CutIndexerTest : public ::testing::Test {
    NiceMock<MockGetCutCount> get_cut_count;
    NiceMock<MockClearCuts> clear_cuts;
    NiceMock<MockGetCuts> get_cuts;
    NiceMock<MockSetCuts> set_cuts;
    indexer_t sut{get_cut_count, clear_cuts, get_cuts, set_cuts, 3};

    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    fingerprint print{.table = {false, true}, .order = {0}};
    cut older{.expression = &model, .root = 1, .frontier = {}};
    cut indexed{.expression = &model, .root = 2, .frontier = {3}};
    size_t kept_count = 1;

    void SetUp() override {
        ON_CALL(get_cut_count, get_cut_count()).WillByDefault([this]() { return kept_count; });
        ON_CALL(get_cuts, get_cuts(_)).WillByDefault(Return(cuts_t{older}));
    }
};

}

TEST_F(CutIndexerTest, TheDefaultCapacityIsFourThousandAndNinetySix) {
    EXPECT_EQ(k_core_default_index_capacity, 4096u);
}

TEST_F(CutIndexerTest, TheCutIsAddedAfterTheCutsAlreadyUnderItsTable) {
    EXPECT_CALL(get_cuts, get_cuts(print.table)).WillOnce(Return(cuts_t{older}));
    EXPECT_CALL(set_cuts, set_cuts(print.table, (cuts_t{older, indexed})));
    sut.index_cut(print, indexed);
}

TEST_F(CutIndexerTest, TheFirstCutUnderATableIsKeptAlone) {
    ON_CALL(get_cuts, get_cuts(_)).WillByDefault(Return(cuts_t{}));
    EXPECT_CALL(set_cuts, set_cuts(print.table, (cuts_t{indexed})));
    sut.index_cut(print, indexed);
}

TEST_F(CutIndexerTest, AnIndexBelowCapacityIsNotCleared) {
    kept_count = 2;
    EXPECT_CALL(clear_cuts, clear_cuts()).Times(0);
    sut.index_cut(print, indexed);
}

TEST_F(CutIndexerTest, AFullIndexIsClearedBeforeTheCutIsKept) {
    kept_count = 3;
    InSequence order;
    EXPECT_CALL(clear_cuts, clear_cuts());
    EXPECT_CALL(get_cuts, get_cuts(print.table)).WillOnce(Return(cuts_t{}));
    EXPECT_CALL(set_cuts, set_cuts(print.table, (cuts_t{indexed})));
    sut.index_cut(print, indexed);
}

TEST_F(CutIndexerTest, AnIndexPastCapacityIsCleared) {
    kept_count = 7;
    EXPECT_CALL(clear_cuts, clear_cuts()).Times(1);
    sut.index_cut(print, indexed);
}

TEST_F(CutIndexerTest, TheDefaultCapacityIsUsedUnlessTheCallerSaysOtherwise) {
    indexer_t defaulted{get_cut_count, clear_cuts, get_cuts, set_cuts};
    kept_count = k_core_default_index_capacity - 1;
    EXPECT_CALL(clear_cuts, clear_cuts()).Times(0);
    defaulted.index_cut(print, indexed);
    kept_count = k_core_default_index_capacity;
    EXPECT_CALL(clear_cuts, clear_cuts()).Times(1);
    defaulted.index_cut(print, indexed);
}
