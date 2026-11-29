#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/pw_uncovered_branch_finder.hpp"

using ::testing::_;
using ::testing::InSequence;
using ::testing::Return;
using ::testing::ReturnArg;

namespace {

struct MockEvaluateAt {
    MOCK_METHOD(std::optional<const expr*>, evaluate_at, (const expr*, const expr*));
};

struct MockMatch {
    MOCK_METHOD(bool, match, (const expr*, const expr*, (std::map<uint32_t, const expr*>&)));
};

struct MockSubstituteHoles {
    MOCK_METHOD(const expr*, substitute_holes, (const expr*, (const std::map<uint32_t, const expr*>&)));
};

struct MockFindHole {
    MOCK_METHOD(const expr::var*, find_hole, (const expr*), (const));
};

struct MockCollectHoles {
    MOCK_METHOD(void, collect_holes, (const expr*, (std::set<uint32_t>&)), (const));
};

// what holds holes is told per test: by default nothing does
struct PwUncoveredBranchFinderTest : ::testing::Test {
    MockEvaluateAt evaluate_at;
    MockMatch match;
    ::testing::NiceMock<MockSubstituteHoles> substitute_holes;
    ::testing::NiceMock<MockFindHole> find_hole;
    ::testing::NiceMock<MockCollectHoles> collect_holes;
    expr_pool pool{};
    const expr* zero = pool.make_functor(30, {});
    const expr* one = pool.make_functor(31, {});
    pw_uncovered_branch_finder<MockEvaluateAt, MockMatch, MockSubstituteHoles, MockFindHole, MockCollectHoles> finder{
        evaluate_at, match, substitute_holes, find_hole, collect_holes,
        pw_symbols{.piecewise = 7, .branch = 8, .region = 9}, {zero, one}};

    PwUncoveredBranchFinderTest() {
        ON_CALL(substitute_holes, substitute_holes(_, _)).WillByDefault(ReturnArg<0>());
    }
    // `holder` holds the holes `indices`, the first of them `hole`
    void hold_holes(const expr* holder, const expr* hole, std::set<uint32_t> indices) {
        ON_CALL(find_hole, find_hole(holder)).WillByDefault(Return(&std::get<expr::var>(hole->content)));
        ON_CALL(collect_holes, collect_holes(holder, _))
            .WillByDefault([indices](const expr*, std::set<uint32_t>& holes) {
                holes.insert(indices.begin(), indices.end());
            });
    }
    const expr* key0 = pool.make_functor(1, {});
    const expr* key1 = pool.make_functor(2, {});
    const expr* value = pool.make_functor(3, {});
    const expr* other_value = pool.make_functor(4, {});
    const expr* branch0 = pool.make_functor(8, {key0, value});
    const expr* branch1 = pool.make_functor(8, {key1, value});
    const expr* otherwise = pool.make_functor(5, {});
};

}

TEST_F(PwUncoveredBranchFinderTest, ABranchWhoseOutputMatchesTheOtherwisesValueIsCovered) {
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, key0)).WillOnce(Return(value));
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, key1)).WillOnce(Return(other_value));
    EXPECT_CALL(match, match(value, value, _)).WillOnce(Return(true));
    EXPECT_CALL(match, match(value, other_value, _)).WillOnce(Return(false));
    EXPECT_EQ(finder.find_uncovered({branch0, branch1}, otherwise).uncovered, std::vector<const expr*>{branch1});
}

TEST_F(PwUncoveredBranchFinderTest, AnOtherwiseWithNoValueCoversNothing) {
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, key0)).WillOnce(Return(std::nullopt));
    EXPECT_EQ(finder.find_uncovered({branch0}, otherwise).uncovered, std::vector<const expr*>{branch0});
}

TEST_F(PwUncoveredBranchFinderTest, ARegionBranchIsNeverCovered) {
    const expr* region = pool.make_functor(9, {key0, value});
    EXPECT_EQ(finder.find_uncovered({region}, otherwise).uncovered, std::vector<const expr*>{region});
}

TEST_F(PwUncoveredBranchFinderTest, EveryBranchIsMatchedUnderOneSharedBinding) {
    const expr* hole = pool.make_var(1);
    std::map<uint32_t, const expr*> seen;
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, key0)).WillOnce(Return(value));
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, key1)).WillOnce(Return(value));
    EXPECT_CALL(match, match(_, value, _))
        .WillOnce([&](const expr*, const expr*, std::map<uint32_t, const expr*>& bindings) {
            bindings.emplace(1, value);
            return true;
        })
        .WillOnce([&](const expr*, const expr*, std::map<uint32_t, const expr*>& bindings) {
            seen = bindings;
            return true;
        });
    hold_holes(hole, hole, {1});
    const expr* holed0 = pool.make_functor(8, {key0, hole});
    const expr* holed1 = pool.make_functor(8, {key1, hole});
    const pw_coverage coverage = finder.find_uncovered({holed0, holed1}, otherwise);
    EXPECT_TRUE(coverage.uncovered.empty());
    EXPECT_EQ(seen, (std::map<uint32_t, const expr*>{{1, value}}));
    EXPECT_EQ(coverage.bindings, (std::map<uint32_t, const expr*>{{1, value}}));
}

TEST_F(PwUncoveredBranchFinderTest, ALabelHoldingSeveralHolesIsMatchedAfterTheOthers) {
    // `?1 + ?2` first, `?2` second: the label with one hole pins its hole before the other is solved for
    const expr* sum = pool.make_functor(20, {pool.make_var(1), pool.make_var(2)});
    const expr* single = pool.make_var(2);
    hold_holes(sum, pool.make_var(1), {1, 2});
    hold_holes(single, single, {2});
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, _)).WillRepeatedly(Return(value));
    InSequence order;
    EXPECT_CALL(match, match(single, value, _)).WillOnce(Return(true));
    EXPECT_CALL(match, match(sum, value, _)).WillOnce(Return(true));
    EXPECT_TRUE(finder.find_uncovered({pool.make_functor(8, {key0, sum}), pool.make_functor(8, {key1, single})},
                                      otherwise).uncovered.empty());
}

TEST_F(PwUncoveredBranchFinderTest, ALabelHoldingAHoleThatFailsIsRetriedOnce) {
    // the second label's hole may be settled by a binding made after its first try
    const expr* hole = pool.make_var(1);
    const expr* holed = pool.make_functor(8, {key0, hole});
    hold_holes(hole, hole, {1});
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, key0)).WillOnce(Return(value));
    EXPECT_CALL(match, match(hole, value, _)).WillOnce(Return(false)).WillOnce(Return(true));
    EXPECT_TRUE(finder.find_uncovered({holed}, otherwise).uncovered.empty());
}

TEST_F(PwUncoveredBranchFinderTest, ALabelWithoutHolesIsMatchedOnce) {
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, key0)).WillOnce(Return(other_value));
    EXPECT_CALL(match, match(value, other_value, _)).WillOnce(Return(false));
    EXPECT_EQ(finder.find_uncovered({branch0}, otherwise).uncovered, std::vector<const expr*>{branch0});
}

TEST_F(PwUncoveredBranchFinderTest, AKeyWhoseHolesStopTheModelIsTriedAtTheFillers) {
    // the model cannot be evaluated at `k(?1)`; at `k(0)` it cannot either, at `k(1)` it gives the label
    const expr* holed_key = pool.make_functor(1, {pool.make_var(1)});
    hold_holes(holed_key, pool.make_var(1), {1});
    const expr* key_at_zero = pool.make_functor(1, {zero});
    const expr* key_at_one = pool.make_functor(1, {one});
    ON_CALL(substitute_holes, substitute_holes(holed_key, std::map<uint32_t, const expr*>{{1, zero}}))
        .WillByDefault(Return(key_at_zero));
    ON_CALL(substitute_holes, substitute_holes(holed_key, std::map<uint32_t, const expr*>{{1, one}}))
        .WillByDefault(Return(key_at_one));
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, holed_key)).WillOnce(Return(std::nullopt));
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, key_at_zero)).WillOnce(Return(std::nullopt));
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, key_at_one)).WillOnce(Return(value));
    EXPECT_CALL(match, match(value, value, _)).WillOnce(Return(true));
    const pw_coverage coverage = finder.find_uncovered({pool.make_functor(8, {holed_key, value})}, otherwise);
    EXPECT_TRUE(coverage.uncovered.empty());
    EXPECT_EQ(coverage.bindings, (std::map<uint32_t, const expr*>{{1, one}}));
}

TEST_F(PwUncoveredBranchFinderTest, AKeyNoFillerSettlesIsNotCovered) {
    const expr* holed_key = pool.make_functor(1, {pool.make_var(1)});
    hold_holes(holed_key, pool.make_var(1), {1});
    ON_CALL(substitute_holes, substitute_holes(_, _)).WillByDefault(Return(key1));
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, _)).WillRepeatedly(Return(std::nullopt));
    const expr* branch = pool.make_functor(8, {holed_key, value});
    const pw_coverage coverage = finder.find_uncovered({branch}, otherwise);
    EXPECT_EQ(coverage.uncovered, std::vector<const expr*>{branch});
    EXPECT_TRUE(coverage.bindings.empty());
}

TEST_F(PwUncoveredBranchFinderTest, AKeyWhoseHolesLeaveTheModelUnmatchedIsTriedAtTheFillers) {
    // at `k(?1)` the model gives something else; at `k(0)` the label
    const expr* holed_key = pool.make_functor(1, {pool.make_var(1)});
    hold_holes(holed_key, pool.make_var(1), {1});
    const expr* key_at_zero = pool.make_functor(1, {zero});
    ON_CALL(substitute_holes, substitute_holes(holed_key, std::map<uint32_t, const expr*>{{1, zero}}))
        .WillByDefault(Return(key_at_zero));
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, holed_key)).WillOnce(Return(other_value));
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, key_at_zero)).WillOnce(Return(value));
    EXPECT_CALL(match, match(value, other_value, _)).WillRepeatedly(Return(false));
    EXPECT_CALL(match, match(value, value, _)).WillOnce(Return(true));
    const pw_coverage coverage = finder.find_uncovered({pool.make_functor(8, {holed_key, value})}, otherwise);
    EXPECT_TRUE(coverage.uncovered.empty());
    EXPECT_EQ(coverage.bindings, (std::map<uint32_t, const expr*>{{1, zero}}));
}

TEST_F(PwUncoveredBranchFinderTest, AModelValueHoldingAHoleKeepsItsBranchOpenForARetry) {
    const expr* hole = pool.make_var(1);
    const expr* holed_value = pool.make_functor(6, {hole});
    hold_holes(holed_value, hole, {1});
    EXPECT_CALL(evaluate_at, evaluate_at(otherwise, key0)).WillOnce(Return(holed_value));
    EXPECT_CALL(match, match(value, holed_value, _)).WillOnce(Return(false)).WillOnce(Return(true));
    EXPECT_TRUE(finder.find_uncovered({branch0}, otherwise).uncovered.empty());
}
