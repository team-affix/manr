#include <cstdint>
#include <map>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/pw_hole_substituter.hpp"

using ::testing::_;
using ::testing::Invoke;

namespace {

struct MockMakeFunctor {
    MOCK_METHOD(const expr*, make_functor, (uint32_t, const std::vector<const expr*>&));
};

struct PwHoleSubstituterTest : ::testing::Test {
    PwHoleSubstituterTest() {
        ON_CALL(make_functor, make_functor(_, _))
            .WillByDefault(Invoke([this](uint32_t id, const std::vector<const expr*>& args) {
                return pool.make_functor(id, args);
            }));
    }
    expr_pool pool{};
    ::testing::NiceMock<MockMakeFunctor> make_functor;
    pw_hole_substituter<MockMakeFunctor> substituter{make_functor};
    const expr* one = pool.make_functor(1, {});
    const expr* two = pool.make_functor(2, {});
    const expr* hole1 = pool.make_var(1);
    const expr* hole2 = pool.make_var(2);
};

}

TEST_F(PwHoleSubstituterTest, ABoundHoleBecomesItsValue) {
    EXPECT_EQ(substituter.substitute_holes(hole1, {{1, two}}), two);
}

TEST_F(PwHoleSubstituterTest, AnUnboundHoleIsLeftAsItIs) {
    EXPECT_EQ(substituter.substitute_holes(hole2, {{1, two}}), hole2);
}

TEST_F(PwHoleSubstituterTest, SubstitutingRebuildsOnlyWhatHoldsABoundHole) {
    const expr* pattern = pool.make_functor(5, {one, hole1, hole2});
    EXPECT_CALL(make_functor, make_functor(5, std::vector<const expr*>{one, two, hole2}));
    EXPECT_EQ(substituter.substitute_holes(pattern, {{1, two}}), pool.make_functor(5, {one, two, hole2}));
}

TEST_F(PwHoleSubstituterTest, AnExpressionWithoutABoundHoleIsNotRebuilt) {
    EXPECT_CALL(make_functor, make_functor(_, _)).Times(0);
    EXPECT_EQ(substituter.substitute_holes(one, {{1, two}}), one);
    EXPECT_EQ(substituter.substitute_holes(pool.make_functor(5, {one, hole2}), {{1, two}}),
              pool.make_functor(5, {one, hole2}));
}

TEST_F(PwHoleSubstituterTest, ABoundValueIsNotSubstitutedIntoAgain) {
    const expr* bound = pool.make_functor(6, {hole2});
    EXPECT_EQ(substituter.substitute_holes(hole1, {{1, bound}, {2, one}}), bound);
}
