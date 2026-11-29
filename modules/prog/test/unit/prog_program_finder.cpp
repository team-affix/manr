#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/prog_program_finder.hpp"

using ::testing::_;
using ::testing::AllOf;
using ::testing::ElementsAre;
using ::testing::Field;
using ::testing::IsEmpty;
using ::testing::Return;
using ::testing::SizeIs;

namespace {

struct MockEnumerate {
    MOCK_METHOD(std::optional<const expr*>, enumerate, (const prog_enumeration&));
};

struct ProgProgramFinderTest : ::testing::Test {
    ::testing::NiceMock<MockEnumerate> enumerate;
    prog_program_finder<MockEnumerate> finder{enumerate};
    const expr input{expr::functor{.id = 101, .args = {}}};
    const expr output{expr::functor{.id = 102, .args = {}}};
    const expr program{expr::functor{.id = 1, .args = {}}};
    prog_spec spec(size_t samples) {
        return prog_spec{.envs = std::vector<std::vector<const expr*>>(samples, {&input}),
                         .outputs = std::vector<const expr*>(samples, &output),
                         .relation = k_prog_relation_permutation};
    }
};

}

TEST_F(ProgProgramFinderTest, TheProgramIsEnumeratedOverTheSpecificationAsItIs) {
    const prog_spec small = spec(3);
    EXPECT_CALL(enumerate, enumerate(AllOf(Field(&prog_enumeration::envs, SizeIs(3)),
                                           Field(&prog_enumeration::exemplars, ElementsAre(&output, &output, &output)),
                                           Field(&prog_enumeration::spec, small),
                                           Field(&prog_enumeration::frames, IsEmpty()),
                                           Field(&prog_enumeration::max_size, 9u),
                                           Field(&prog_enumeration::max_terms, 500u))))
        .WillOnce(Return(&program));
    EXPECT_EQ(finder.find_program(small, 9, 500), std::optional<const expr*>(&program));
}

TEST_F(ProgProgramFinderTest, OnlyTheFirstEnvironmentsAreProbes) {
    const prog_spec large = spec(k_prog_default_max_probes + 6);
    EXPECT_CALL(enumerate, enumerate(AllOf(Field(&prog_enumeration::envs, SizeIs(k_prog_default_max_probes)),
                                           Field(&prog_enumeration::spec, large))))
        .WillOnce(Return(&program));
    EXPECT_EQ(finder.find_program(large, 9, 500), std::optional<const expr*>(&program));
}

TEST_F(ProgProgramFinderTest, AnEmptySpecificationHasNoProgram) {
    EXPECT_CALL(enumerate, enumerate(_)).Times(0);
    EXPECT_FALSE(finder.find_program(spec(0), 9, 500).has_value());
}

TEST_F(ProgProgramFinderTest, NoProgramEnumeratedIsNoProgramFound) {
    ON_CALL(enumerate, enumerate(_)).WillByDefault(Return(std::nullopt));
    EXPECT_FALSE(finder.find_program(spec(3), 9, 500).has_value());
}
