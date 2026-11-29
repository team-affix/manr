#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "hypotheses/prog_enumerative_hypotheses.hpp"

using ::testing::_;
using ::testing::ElementsAre;
using ::testing::IsEmpty;
using ::testing::Return;

namespace {

struct MockBuildSpec {
    MOCK_METHOD(prog_spec, build_spec, ((const std::vector<pw_data_point>&)));
};
struct MockFindProgram {
    MOCK_METHOD(std::optional<const expr*>, find_program, (const prog_spec&, size_t, size_t));
};

struct ProgEnumerativeHypothesesTest : ::testing::Test {
    ProgEnumerativeHypothesesTest() {
        ON_CALL(build_spec, build_spec(_)).WillByDefault(Return(spec(3)));
        ON_CALL(find_program, find_program(_, _, _)).WillByDefault(Return(&program));
    }
    prog_spec spec(size_t samples) const {
        return prog_spec{.envs = std::vector<std::vector<const expr*>>(samples, {&input}),
                         .outputs = std::vector<const expr*>(samples, &output),
                         .relation = k_prog_relation_equal};
    }
    ::testing::NiceMock<MockBuildSpec> build_spec;
    ::testing::NiceMock<MockFindProgram> find_program;
    prog_enumerative_hypotheses<MockBuildSpec, MockFindProgram> hypotheses{build_spec, find_program, 12, 900, 3, 2};
    const expr input{expr::functor{.id = 101, .args = {}}};
    const expr output{expr::functor{.id = 102, .args = {}}};
    const expr other{expr::functor{.id = 103, .args = {}}};
    const expr program{expr::functor{.id = 1, .args = {}}};
    const std::vector<pw_data_point> points{{.input = &input, .output = &output}};
    std::vector<const expr*> out{};
};

}

TEST_F(ProgEnumerativeHypothesesTest, TheProgramFoundForTheDataSetsSpecificationIsProposed) {
    EXPECT_CALL(build_spec, build_spec(points)).WillOnce(Return(spec(3)));
    EXPECT_CALL(find_program, find_program(spec(3), 12u, 900u)).WillOnce(Return(&program));
    hypotheses.propose_hypotheses(points, out);
    EXPECT_THAT(out, ElementsAre(&program));
}

TEST_F(ProgEnumerativeHypothesesTest, TooFewSamplesAreNotSearched) {
    ON_CALL(build_spec, build_spec(_)).WillByDefault(Return(spec(2)));
    EXPECT_CALL(find_program, find_program(_, _, _)).Times(0);
    hypotheses.propose_hypotheses(points, out);
    EXPECT_THAT(out, IsEmpty());
}

TEST_F(ProgEnumerativeHypothesesTest, NoProgramFoundProposesNothing) {
    ON_CALL(find_program, find_program(_, _, _)).WillByDefault(Return(std::nullopt));
    hypotheses.propose_hypotheses(points, out);
    EXPECT_THAT(out, IsEmpty());
}

TEST_F(ProgEnumerativeHypothesesTest, TheSameSamplesAreSearchedOnce) {
    EXPECT_CALL(find_program, find_program(_, _, _)).WillOnce(Return(&program));
    hypotheses.propose_hypotheses(points, out);
    hypotheses.propose_hypotheses(points, out);
    EXPECT_THAT(out, ElementsAre(&program, &program));
}

TEST_F(ProgEnumerativeHypothesesTest, OnlyTheFirstSetsOfSamplesAreSearched) {
    EXPECT_CALL(find_program, find_program(_, _, _)).Times(2);
    hypotheses.propose_hypotheses(points, out);
    hypotheses.propose_hypotheses({{.input = &other, .output = &output}}, out);
    hypotheses.propose_hypotheses({{.input = &input, .output = &other}}, out);
    EXPECT_THAT(out, ElementsAre(&program, &program));
}
