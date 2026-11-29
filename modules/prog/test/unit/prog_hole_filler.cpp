#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/prog_hole_filler.hpp"

using ::testing::_;
using ::testing::AllOf;
using ::testing::ElementsAre;
using ::testing::Field;
using ::testing::Return;
using ::testing::SizeIs;

namespace {

struct MockEnumerate {
    MOCK_METHOD(std::optional<const expr*>, enumerate, (const prog_enumeration&));
};

struct ProgHoleFillerTest : ::testing::Test {
    ::testing::NiceMock<MockEnumerate> enumerate;
    prog_hole_filler<MockEnumerate> filler{enumerate};
    const expr value{expr::functor{.id = 101, .args = {}}};
    const expr exemplar{expr::functor{.id = 100, .args = {}}};
    const expr marker{expr::functor{.id = 60, .args = {}}};
    const expr frame{expr::functor{.id = 61, .args = {&marker}}};
    const expr filled{expr::functor{.id = 61, .args = {&value}}};
    prog_hole hole(size_t scope, size_t samples) {
        return prog_hole{.frames = {&frame},
                         .marker = &marker,
                         .scope_envs = std::vector<std::vector<const expr*>>(scope, {&value}),
                         .exemplar = &exemplar,
                         .spec = prog_spec{.envs = std::vector<std::vector<const expr*>>(samples, {&value}),
                                           .outputs = std::vector<const expr*>(samples, &value),
                                           .relation = k_prog_relation_truth},
                         .max_size = 6,
                         .max_terms = 700};
    }
};

}

TEST_F(ProgHoleFillerTest, TheContentIsEnumeratedInTheHolesScopeAndCheckedThroughItsFrames) {
    const prog_hole small = hole(4, 3);
    EXPECT_CALL(enumerate, enumerate(AllOf(Field(&prog_enumeration::envs, SizeIs(4)),
                                           Field(&prog_enumeration::exemplars, ElementsAre(&exemplar)),
                                           Field(&prog_enumeration::spec, small.spec),
                                           Field(&prog_enumeration::frames, ElementsAre(&frame)),
                                           Field(&prog_enumeration::marker, &marker),
                                           Field(&prog_enumeration::max_size, 6u),
                                           Field(&prog_enumeration::max_terms, 700u))))
        .WillOnce(Return(&filled));
    EXPECT_EQ(filler.fill_hole(small), std::optional<const expr*>(&filled));
}

TEST_F(ProgHoleFillerTest, OnlyTheFirstScopeEnvironmentsAreSearched) {
    EXPECT_CALL(enumerate, enumerate(Field(&prog_enumeration::envs, SizeIs(k_prog_default_max_scope_envs))))
        .WillOnce(Return(&filled));
    EXPECT_EQ(filler.fill_hole(hole(k_prog_default_max_scope_envs + 10, 3)), std::optional<const expr*>(&filled));
}

TEST_F(ProgHoleFillerTest, AHoleWithoutAScopeIsNotFilled) {
    EXPECT_CALL(enumerate, enumerate(_)).Times(0);
    EXPECT_FALSE(filler.fill_hole(hole(0, 3)).has_value());
}

TEST_F(ProgHoleFillerTest, AHoleWithoutASpecificationIsNotFilled) {
    EXPECT_CALL(enumerate, enumerate(_)).Times(0);
    EXPECT_FALSE(filler.fill_hole(hole(4, 0)).has_value());
}
