#include <cstdint>
#include <map>
#include <optional>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/hole_finder.hpp"
#include "infrastructure/pw_hole_matcher.hpp"
#include "infrastructure/pw_hole_substituter.hpp"

using ::testing::_;
using ::testing::Return;

namespace {

struct MockSolveHoles {
    using bindings_t = std::map<uint32_t, const expr*>;
    MOCK_METHOD(std::optional<bindings_t>, solve_holes, (const expr*, const expr*, const bindings_t&));
};

// the matcher over the real substituter and hole finder, with the domain's solving mocked
struct PwHoleMatcherIntegrationTest : ::testing::Test {
    ::testing::NiceMock<MockSolveHoles> solve_holes;
    expr_pool pool{};
    pw_hole_substituter<expr_pool> substituter{pool};
    hole_finder finder{};
    pw_hole_matcher<MockSolveHoles, pw_hole_substituter<expr_pool>, hole_finder> matcher{solve_holes, substituter,
                                                                                         finder};
    std::map<uint32_t, const expr*> bindings;
    const expr* one = pool.make_functor(1, {});
    const expr* two = pool.make_functor(2, {});
    const expr* hole1 = pool.make_var(1);
    const expr* hole2 = pool.make_var(2);
};

}

TEST_F(PwHoleMatcherIntegrationTest, AnIdenticalValueMatchesWithoutBinding) {
    EXPECT_TRUE(matcher.match(one, one, bindings));
    EXPECT_TRUE(bindings.empty());
}

TEST_F(PwHoleMatcherIntegrationTest, ADifferentValueWithoutHolesDoesNotMatch) {
    EXPECT_CALL(solve_holes, solve_holes(_, _, _)).Times(0);
    EXPECT_FALSE(matcher.match(one, two, bindings));
}

TEST_F(PwHoleMatcherIntegrationTest, AHoleBindsToTheValue) {
    EXPECT_TRUE(matcher.match(hole1, two, bindings));
    EXPECT_EQ(bindings, (std::map<uint32_t, const expr*>{{1, two}}));
}

TEST_F(PwHoleMatcherIntegrationTest, ABoundHoleMatchesOnlyItsValue) {
    bindings.emplace(1, one);
    EXPECT_FALSE(matcher.match(hole1, two, bindings));
    EXPECT_TRUE(matcher.match(hole1, one, bindings));
}

TEST_F(PwHoleMatcherIntegrationTest, FunctorsOfTheSameShapeMatchArgumentByArgument) {
    const expr* pattern = pool.make_functor(5, {one, hole1});
    const expr* value = pool.make_functor(5, {one, two});
    EXPECT_TRUE(matcher.match(pattern, value, bindings));
    EXPECT_EQ(bindings, (std::map<uint32_t, const expr*>{{1, two}}));
}

TEST_F(PwHoleMatcherIntegrationTest, AFailedMatchLeavesTheBindingsUnchanged) {
    const expr* pattern = pool.make_functor(5, {hole1, hole2, one});
    const expr* value = pool.make_functor(5, {one, two, two});
    EXPECT_FALSE(matcher.match(pattern, value, bindings));
    EXPECT_TRUE(bindings.empty());
}

TEST_F(PwHoleMatcherIntegrationTest, AnOtherwiseUnmatchedPatternIsSolvedByTheDomain) {
    const expr* pattern = pool.make_functor(6, {two, hole2});
    EXPECT_CALL(solve_holes, solve_holes(pattern, one, _)).WillOnce(Return(MockSolveHoles::bindings_t{{2, two}}));
    EXPECT_TRUE(matcher.match(pattern, one, bindings));
    EXPECT_EQ(bindings, (std::map<uint32_t, const expr*>{{2, two}}));
}

TEST_F(PwHoleMatcherIntegrationTest, ABoundHoleIsSubstitutedBeforeTheDomainComparesThePattern) {
    bindings.emplace(2, one);
    const expr* pattern = pool.make_functor(6, {two, hole2});
    EXPECT_CALL(solve_holes, solve_holes(pool.make_functor(6, {two, one}), one, _)).WillOnce(Return(std::nullopt));
    EXPECT_FALSE(matcher.match(pattern, one, bindings));
    EXPECT_EQ(bindings, (std::map<uint32_t, const expr*>{{2, one}}));
}

TEST_F(PwHoleMatcherIntegrationTest, APatternWithTwoHolesIsSolvedByTheDomainForBoth) {
    const expr* pattern = pool.make_functor(6, {hole1, hole2});
    EXPECT_CALL(solve_holes, solve_holes(pattern, one, _))
        .WillOnce(Return(MockSolveHoles::bindings_t{{1, two}, {2, one}}));
    EXPECT_TRUE(matcher.match(pattern, one, bindings));
    EXPECT_EQ(bindings, (std::map<uint32_t, const expr*>{{1, two}, {2, one}}));
}

TEST_F(PwHoleMatcherIntegrationTest, AValueHoldingAHoleIsMatchedAgainstAnOutputWithout) {
    const expr* value = pool.make_functor(6, {two, hole1});
    EXPECT_CALL(solve_holes, solve_holes(value, one, _)).WillOnce(Return(MockSolveHoles::bindings_t{{1, two}}));
    EXPECT_TRUE(matcher.match(one, value, bindings));
    EXPECT_EQ(bindings, (std::map<uint32_t, const expr*>{{1, two}}));
}

TEST_F(PwHoleMatcherIntegrationTest, AnUnsolvedPatternDoesNotMatch) {
    EXPECT_CALL(solve_holes, solve_holes(_, _, _)).WillOnce(Return(std::nullopt));
    EXPECT_FALSE(matcher.match(pool.make_functor(6, {hole1, hole2}), one, bindings));
}

TEST_F(PwHoleMatcherIntegrationTest, BoundHolesAreSubstitutedAndTheSettledPatternIsComparedByTheDomain) {
    // `?1` bound to `2 - ?2`, `?2` to 1: the pattern `?1` is settled to `2 - 1`, which the domain says is 1
    const expr* difference = pool.make_functor(9, {two, one});
    bindings.emplace(1, difference);
    EXPECT_CALL(solve_holes, solve_holes(difference, one, _)).WillOnce(Return(std::map<uint32_t, const expr*>{}));
    EXPECT_TRUE(matcher.match(hole1, one, bindings));
}

TEST_F(PwHoleMatcherIntegrationTest, ABindingInTermsOfAnotherHoleIsClosedOnceThatHoleIsBound) {
    // `?1 = 2 - ?2` first, then `?2 = 1`: the first binding becomes `2 - 1`
    const expr* sum = pool.make_functor(8, {hole1, hole2});
    const expr* difference = pool.make_functor(9, {two, hole2});
    EXPECT_CALL(solve_holes, solve_holes(sum, two, _))
        .WillOnce(Return(std::map<uint32_t, const expr*>{{1, difference}}));
    EXPECT_TRUE(matcher.match(sum, two, bindings));
    EXPECT_TRUE(matcher.match(hole2, one, bindings));
    EXPECT_EQ(bindings, (std::map<uint32_t, const expr*>{{1, pool.make_functor(9, {two, one})}, {2, one}}));
}
