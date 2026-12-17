#include <memory>
#include <optional>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_synthesis_perturber.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockMakeCut {
    MOCK_METHOD(std::optional<dag_cut>, make_cut, (expression&));
};
struct MockReadCut {
    MOCK_METHOD(traced_cut, read_cut, (const cut&));
};
struct MockTransposeColumns {
    MOCK_METHOD(std::vector<example>, transpose_columns, (const example_columns&), (const));
};
struct MockDeduplicate {
    MOCK_METHOD(std::vector<example>, deduplicate, (const std::vector<example>&));
};
struct MockCollectCandidates {
    MOCK_METHOD(definitions_t, collect_candidates, (const function_signature&, const std::vector<example>&));
};
struct MockChooseCandidate {
    MOCK_METHOD(std::shared_ptr<const function_definition>, choose_candidate,
                (const traced_cut&, const std::vector<dag_usage>&, const definitions_t&));
};
struct MockTryWriteCandidate {
    MOCK_METHOD(bool, try_write_candidate,
                (const traced_cut&, const std::vector<dag_usage>&, std::shared_ptr<const function_definition>));
};
struct MockCoolNode {
    MOCK_METHOD(void, cool_node, (node_id));
};

// The cut made is rooted at 1. The cut read has one input over two evaluations: the first sees two rows, the second
// one row like the first, so the rows transposed from both are three, two alike; the deduplicator keeps the first two.
// Two candidates are collected, the chooser picks the first, and it is written.
struct DagSynthesisPerturberTest : public ::testing::Test {
    NiceMock<MockMakeCut> make_cut;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockTransposeColumns> transpose_columns;
    NiceMock<MockDeduplicate> deduplicate;
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockChooseCandidate> choose_candidate;
    NiceMock<MockTryWriteCandidate> try_write_candidate;
    NiceMock<MockCoolNode> cool_node;
    dag_synthesis_perturber<NiceMock<MockMakeCut>, NiceMock<MockReadCut>, NiceMock<MockTransposeColumns>,
                            NiceMock<MockDeduplicate>, NiceMock<MockCollectCandidates>,
                            NiceMock<MockChooseCandidate>, NiceMock<MockTryWriteCandidate>, NiceMock<MockCoolNode>>
        sut{make_cut,           read_cut,         transpose_columns,   deduplicate,
            collect_candidates, choose_candidate, try_write_candidate, cool_node};

    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};
    cut made{.expression = &model, .root = 1, .frontier = {}};
    std::vector<dag_usage> usages{dag_usage{.parent = std::nullopt, .slot = 0}};
    example first_row{.inputs = {true}, .output = false};
    example second_row{.inputs = {false}, .output = true};
    example_columns first_seen{.inputs = columns{.row_count = 2, .bits = {{true, false}}}, .output = {false, true}};
    example_columns second_seen{.inputs = columns{.row_count = 1, .bits = {{true}}}, .output = {false}};
    traced_cut traced{.cut = made,
                      .region = cut_region{.interior = {1}, .edges = {}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 1},
                      .rows = {cut_row{.evaluation = nullptr, .trace_record = nullptr, .seen = first_seen,
                                       .interior_steps = 1},
                               cut_row{.evaluation = nullptr, .trace_record = nullptr, .seen = second_seen,
                                       .interior_steps = 1}}};
    std::shared_ptr<const function_definition> first_candidate = std::make_shared<const function_definition>(
        function_definition{.name = "first", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> second_candidate = std::make_shared<const function_definition>(
        function_definition{.name = "second", .parameter_count = 1, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(make_cut, make_cut(_)).WillByDefault(Return(dag_cut{.cut = made, .usages = usages}));
        ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
        ON_CALL(transpose_columns, transpose_columns(first_seen))
            .WillByDefault(Return(std::vector<example>{first_row, second_row}));
        ON_CALL(transpose_columns, transpose_columns(second_seen))
            .WillByDefault(Return(std::vector<example>{first_row}));
        ON_CALL(deduplicate, deduplicate(_)).WillByDefault(Return(std::vector<example>{first_row, second_row}));
        ON_CALL(collect_candidates, collect_candidates(_, _))
            .WillByDefault(Return(definitions_t{first_candidate, second_candidate}));
        ON_CALL(choose_candidate, choose_candidate(_, _, _)).WillByDefault(Return(first_candidate));
        ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(DagSynthesisPerturberTest, AModelWithNoCutIsLeftAloneAndNothingElseIsAsked) {
    EXPECT_CALL(make_cut, make_cut(Ref(model))).WillOnce(Return(std::nullopt));
    EXPECT_CALL(read_cut, read_cut(_)).Times(0);
    EXPECT_CALL(transpose_columns, transpose_columns(_)).Times(0);
    EXPECT_CALL(deduplicate, deduplicate(_)).Times(0);
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_CALL(choose_candidate, choose_candidate(_, _, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_CALL(cool_node, cool_node(_)).Times(0);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagSynthesisPerturberTest, TheCutMadeOfTheModelIsRead) {
    const cut other{.expression = &model, .root = 2, .frontier = {4}};
    EXPECT_CALL(make_cut, make_cut(Ref(model))).WillOnce(Return(dag_cut{.cut = other, .usages = usages}));
    EXPECT_CALL(read_cut, read_cut(other)).WillOnce(Return(traced));
    sut.perturb_synthesis(model);
}

TEST_F(DagSynthesisPerturberTest, ACutNoEvaluationSeesIsLeftAlone) {
    traced.rows.clear();
    ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagSynthesisPerturberTest, CandidatesAreSynthesizedFromTheCutsSignatureAndItsDeduplicatedRowsAlone) {
    EXPECT_CALL(deduplicate, deduplicate(Eq(std::vector<example>{first_row, second_row, first_row})))
        .WillOnce(Return(std::vector<example>{second_row}));
    EXPECT_CALL(collect_candidates,
                collect_candidates(function_signature{.parameter_count = 1}, Eq(std::vector<example>{second_row})))
        .WillOnce(Return(definitions_t{first_candidate}));
    sut.perturb_synthesis(model);
}

TEST_F(DagSynthesisPerturberTest, TheSeenColumnsOfEveryEvaluationAreTransposed) {
    EXPECT_CALL(transpose_columns, transpose_columns(first_seen))
        .WillOnce(Return(std::vector<example>{first_row, second_row}));
    EXPECT_CALL(transpose_columns, transpose_columns(second_seen)).WillOnce(Return(std::vector<example>{first_row}));
    sut.perturb_synthesis(model);
}

TEST_F(DagSynthesisPerturberTest, TheRowsOfEveryEvaluationAreConcatenatedInOrderBeforeDeduplication) {
    ON_CALL(transpose_columns, transpose_columns(first_seen))
        .WillByDefault(Return(std::vector<example>{second_row}));
    ON_CALL(transpose_columns, transpose_columns(second_seen))
        .WillByDefault(Return(std::vector<example>{first_row, second_row}));
    EXPECT_CALL(deduplicate, deduplicate(Eq(std::vector<example>{second_row, first_row, second_row})))
        .WillOnce(Return(std::vector<example>{second_row, first_row}));
    sut.perturb_synthesis(model);
}

TEST_F(DagSynthesisPerturberTest, EvaluationsThatSawNoRowsLeaveTheCutAloneAndCoolItsRoot) {
    ON_CALL(transpose_columns, transpose_columns(_)).WillByDefault(Return(std::vector<example>{}));
    EXPECT_CALL(deduplicate, deduplicate(_)).Times(0);
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_CALL(cool_node, cool_node(1)).Times(1);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagSynthesisPerturberTest, NoCandidateLeavesTheModelAlone) {
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(definitions_t{}));
    EXPECT_CALL(choose_candidate, choose_candidate(_, _, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagSynthesisPerturberTest, TheChooserIsHandedEveryCollectedCandidate) {
    EXPECT_CALL(choose_candidate, choose_candidate(_, usages, Eq(definitions_t{first_candidate, second_candidate})))
        .WillOnce(Return(first_candidate));
    sut.perturb_synthesis(model);
}

TEST_F(DagSynthesisPerturberTest, TheCandidateChosenIsTriedInTheCutsPlaceAndWhetherItWasWrittenIsReturned) {
    ON_CALL(choose_candidate, choose_candidate(_, _, _)).WillByDefault(Return(second_candidate));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, usages, second_candidate))
        .WillOnce([this](const traced_cut& tried, const std::vector<dag_usage>&,
                         std::shared_ptr<const function_definition>) {
            EXPECT_EQ(tried.cut, traced.cut);
            return true;
        });
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(DagSynthesisPerturberTest, ACandidateTheWriterRefusesLeavesTheModelUnchanged) {
    ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagSynthesisPerturberTest, TheChooserIsHandedTheTracedCut) {
    EXPECT_CALL(choose_candidate, choose_candidate(_, _, _))
        .WillOnce([this](const traced_cut& chosen_for, const std::vector<dag_usage>&, const definitions_t&) {
            EXPECT_EQ(chosen_for.cut, traced.cut);
            EXPECT_EQ(chosen_for.signature, traced.signature);
            return first_candidate;
        });
    sut.perturb_synthesis(model);
}

TEST_F(DagSynthesisPerturberTest, KeepingTheCutAsItIsWritesNothingAndLeavesTheModelUnchanged) {
    ON_CALL(choose_candidate, choose_candidate(_, _, _)).WillByDefault(Return(nullptr));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagSynthesisPerturberTest, ACutNoEvaluationSeesCoolsItsRoot) {
    traced.rows.clear();
    ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
    EXPECT_CALL(cool_node, cool_node(1)).Times(1);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagSynthesisPerturberTest, ACutNoEvaluationSeesAsksForNoDeduplicationOrChoice) {
    traced.rows.clear();
    ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
    EXPECT_CALL(deduplicate, deduplicate(_)).Times(0);
    EXPECT_CALL(choose_candidate, choose_candidate(_, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagSynthesisPerturberTest, NoCandidateCoolsTheCutsRoot) {
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(definitions_t{}));
    EXPECT_CALL(cool_node, cool_node(1)).Times(1);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagSynthesisPerturberTest, KeepingTheCutAsItIsCoolsItsRoot) {
    ON_CALL(choose_candidate, choose_candidate(_, _, _)).WillByDefault(Return(nullptr));
    EXPECT_CALL(cool_node, cool_node(1)).Times(1);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagSynthesisPerturberTest, ACandidateTheWriterRefusesCoolsTheCutsRootOnceTheWriteIsTried) {
    ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(false));
    ::testing::InSequence order;
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, usages, first_candidate));
    EXPECT_CALL(cool_node, cool_node(1)).Times(1);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(DagSynthesisPerturberTest, AWrittenCandidateCoolsNothing) {
    EXPECT_CALL(cool_node, cool_node(_)).Times(0);
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(DagSynthesisPerturberTest, TheRootOfTheCutMadeIsTheOneCooled) {
    const cut other{.expression = &model, .root = 2, .frontier = {4}};
    traced.cut = other;
    EXPECT_CALL(make_cut, make_cut(Ref(model))).WillOnce(Return(dag_cut{.cut = other, .usages = usages}));
    ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
    ON_CALL(choose_candidate, choose_candidate(_, _, _)).WillByDefault(Return(nullptr));
    EXPECT_CALL(cool_node, cool_node(_)).Times(0);
    EXPECT_CALL(cool_node, cool_node(2)).Times(1);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}
