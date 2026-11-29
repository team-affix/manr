#include <cstdint>
#include <map>
#include <optional>
#include <variant>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/pw_hole_matcher.hpp"

using ::testing::_;
using ::testing::Return;
using ::testing::ReturnArg;

namespace {

using bindings_t = std::map<uint32_t, const expr*>;

struct MockSolveHoles {
    MOCK_METHOD(std::optional<bindings_t>, solve_holes, (const expr*, const expr*, const bindings_t&));
};

struct MockSubstituteHoles {
    MOCK_METHOD(const expr*, substitute_holes, (const expr*, const bindings_t&));
};

struct MockFindHole {
    MOCK_METHOD(const expr::var*, find_hole, (const expr*), (const));
};

// substituting changes nothing and nothing holds a hole unless a test says so
struct PwHoleMatcherTest : ::testing::Test {
    PwHoleMatcherTest() {
        ON_CALL(substitute_holes, substitute_holes(_, _)).WillByDefault(ReturnArg<0>());
    }
    void hold_hole(const expr* holder, const expr* hole) {
        ON_CALL(find_hole, find_hole(holder)).WillByDefault(Return(&std::get<expr::var>(hole->content)));
    }
    ::testing::NiceMock<MockSolveHoles> solve_holes;
    ::testing::NiceMock<MockSubstituteHoles> substitute_holes;
    ::testing::NiceMock<MockFindHole> find_hole;
    pw_hole_matcher<MockSolveHoles, MockSubstituteHoles, MockFindHole> matcher{solve_holes, substitute_holes,
                                                                               find_hole};
    expr_pool pool{};
    bindings_t bindings;
    const expr* one = pool.make_functor(1, {});
    const expr* two = pool.make_functor(2, {});
    const expr* hole1 = pool.make_var(1);
};

}

TEST_F(PwHoleMatcherTest, AnIdenticalValueMatchesWithoutBinding) {
    EXPECT_TRUE(matcher.match(one, one, bindings));
    EXPECT_TRUE(bindings.empty());
}

TEST_F(PwHoleMatcherTest, ADifferentValueWithoutHolesDoesNotMatch) {
    EXPECT_CALL(solve_holes, solve_holes(_, _, _)).Times(0);
    EXPECT_FALSE(matcher.match(one, two, bindings));
}

TEST_F(PwHoleMatcherTest, ThePatternSettledByTheBindingsIsComparedToTheValue) {
    bindings.emplace(1, two);
    ON_CALL(substitute_holes, substitute_holes(hole1, bindings)).WillByDefault(Return(two));
    EXPECT_TRUE(matcher.match(hole1, two, bindings));
}

TEST_F(PwHoleMatcherTest, ASettledPatternWithoutHolesIsComparedByTheDomain) {
    const expr* difference = pool.make_functor(9, {two, one});
    bindings.emplace(1, difference);
    ON_CALL(substitute_holes, substitute_holes(hole1, _)).WillByDefault(Return(difference));
    EXPECT_CALL(solve_holes, solve_holes(difference, one, _)).WillOnce(Return(bindings_t{}));
    EXPECT_TRUE(matcher.match(hole1, one, bindings));
}

TEST_F(PwHoleMatcherTest, AHoleBindsToTheValue) {
    hold_hole(hole1, hole1);
    EXPECT_TRUE(matcher.match(hole1, two, bindings));
    EXPECT_EQ(bindings, (bindings_t{{1, two}}));
}

TEST_F(PwHoleMatcherTest, APatternHoldingAHoleIsSolvedByTheDomainWhenItsShapeDiffers) {
    const expr* pattern = pool.make_functor(6, {two, hole1});
    hold_hole(pattern, hole1);
    EXPECT_CALL(solve_holes, solve_holes(pattern, one, _)).WillOnce(Return(bindings_t{{1, two}}));
    EXPECT_TRUE(matcher.match(pattern, one, bindings));
    EXPECT_EQ(bindings, (bindings_t{{1, two}}));
}

TEST_F(PwHoleMatcherTest, TheBindingsAreClosedBySubstitutingThemIntoOneAnother) {
    const expr* pattern = pool.make_functor(6, {two, hole1});
    const expr* closed = pool.make_functor(7, {});
    hold_hole(pattern, hole1);
    ON_CALL(solve_holes, solve_holes(pattern, one, _)).WillByDefault(Return(bindings_t{{1, two}}));
    ON_CALL(substitute_holes, substitute_holes(two, bindings_t{{1, two}})).WillByDefault(Return(closed));
    EXPECT_TRUE(matcher.match(pattern, one, bindings));
    EXPECT_EQ(bindings, (bindings_t{{1, closed}}));
}
