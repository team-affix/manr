#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/synthesis_perturber.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockFindCuts {
    MOCK_METHOD(std::vector<cut>, find_cuts, (expression&));
};
struct MockReadCut {
    MOCK_METHOD(traced_cut, read_cut, (const cut&));
};
struct MockDeduplicate {
    MOCK_METHOD(std::vector<example>, deduplicate, (const std::vector<example>&));
};
struct MockCollectCandidates {
    MOCK_METHOD(definitions_t, collect_candidates, (const function_signature&, const std::vector<example>&));
};
struct MockChooseCandidate {
    MOCK_METHOD(std::shared_ptr<const function_definition>, choose_candidate, (const definitions_t&));
};
struct MockTryWriteCandidate {
    MOCK_METHOD(bool, try_write_candidate,
                (const traced_cut&, std::shared_ptr<const function_definition>, expression&));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// The model has two cuts, rooted at 1 and 2. The cut read has one input and three rows, two of them alike; the
// deduplicator keeps the first two. Two candidates are collected, and the chooser picks the first.
struct SynthesisPerturberTest : public ::testing::Test {
    NiceMock<MockFindCuts> find_cuts;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockDeduplicate> deduplicate;
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockChooseCandidate> choose_candidate;
    NiceMock<MockTryWriteCandidate> try_write_candidate;
    NiceMock<MockDraw> draw;
    synthesis_perturber<NiceMock<MockFindCuts>, NiceMock<MockReadCut>, NiceMock<MockDeduplicate>,
                        NiceMock<MockCollectCandidates>, NiceMock<MockChooseCandidate>,
                        NiceMock<MockTryWriteCandidate>, NiceMock<MockDraw>>
        sut{find_cuts, read_cut, deduplicate, collect_candidates, choose_candidate, try_write_candidate, draw};

    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};
    std::vector<cut> cuts{cut{.expression = &model, .root = 1, .frontier = {}},
                          cut{.expression = &model, .root = 2, .frontier = {}}};
    example first_row{.inputs = {true}, .output = false};
    example second_row{.inputs = {false}, .output = true};
    traced_cut traced{.cut = cuts[0],
                      .region = cut_region{.interior = {1}, .edges = {}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 1},
                      .rows = {cut_row{.evaluation = nullptr, .trace_record = nullptr, .example = first_row,
                                       .interior_steps = 1},
                               cut_row{.evaluation = nullptr, .trace_record = nullptr, .example = second_row,
                                       .interior_steps = 1},
                               cut_row{.evaluation = nullptr, .trace_record = nullptr, .example = first_row,
                                       .interior_steps = 1}}};
    std::shared_ptr<const function_definition> first_candidate = std::make_shared<const function_definition>(
        function_definition{.name = "first", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> second_candidate = std::make_shared<const function_definition>(
        function_definition{.name = "second", .parameter_count = 1, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(find_cuts, find_cuts(_)).WillByDefault(Return(cuts));
        ON_CALL(draw, draw(_)).WillByDefault(Return(0));
        ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
        ON_CALL(deduplicate, deduplicate(_)).WillByDefault(Return(std::vector<example>{first_row, second_row}));
        ON_CALL(collect_candidates, collect_candidates(_, _))
            .WillByDefault(Return(definitions_t{first_candidate, second_candidate}));
        ON_CALL(choose_candidate, choose_candidate(_)).WillByDefault(Return(first_candidate));
        ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(SynthesisPerturberTest, AModelWithNoCutIsLeftAlone) {
    EXPECT_CALL(find_cuts, find_cuts(Ref(model))).WillOnce(Return(std::vector<cut>{}));
    EXPECT_CALL(read_cut, read_cut(_)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(SynthesisPerturberTest, TheCutDrawnAmongTheModelsCutsIsRead) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_CALL(read_cut, read_cut(cuts[1])).WillOnce(Return(traced));
    sut.perturb_synthesis(model);
}

TEST_F(SynthesisPerturberTest, ACutNoEvaluationSeesIsLeftAlone) {
    traced.rows.clear();
    ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(SynthesisPerturberTest, CandidatesAreSynthesizedFromTheCutsSignatureAndItsDeduplicatedRowsAlone) {
    EXPECT_CALL(deduplicate, deduplicate(Eq(std::vector<example>{first_row, second_row, first_row})))
        .WillOnce(Return(std::vector<example>{second_row}));
    EXPECT_CALL(collect_candidates,
                collect_candidates(function_signature{.parameter_count = 1}, Eq(std::vector<example>{second_row})))
        .WillOnce(Return(definitions_t{first_candidate}));
    sut.perturb_synthesis(model);
}

TEST_F(SynthesisPerturberTest, NoCandidateLeavesTheModelAlone) {
    ON_CALL(collect_candidates, collect_candidates(_, _)).WillByDefault(Return(definitions_t{}));
    EXPECT_CALL(choose_candidate, choose_candidate(_)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_synthesis(model));
}

TEST_F(SynthesisPerturberTest, TheChooserIsHandedEveryCollectedCandidate) {
    EXPECT_CALL(choose_candidate, choose_candidate(Eq(definitions_t{first_candidate, second_candidate})))
        .WillOnce(Return(first_candidate));
    sut.perturb_synthesis(model);
}

TEST_F(SynthesisPerturberTest, OnlyTheCutIsDrawnTheCandidateIsLeftToTheChooser) {
    EXPECT_CALL(draw, draw(_)).Times(0);
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(0));
    sut.perturb_synthesis(model);
}

TEST_F(SynthesisPerturberTest, TheCandidateChosenIsTriedInTheCutsPlaceAndWhetherItWasWrittenIsReturned) {
    ON_CALL(choose_candidate, choose_candidate(_)).WillByDefault(Return(second_candidate));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, second_candidate, Ref(model)))
        .WillOnce([this](const traced_cut& tried, std::shared_ptr<const function_definition>, expression&) {
            EXPECT_EQ(tried.cut, traced.cut);
            return true;
        });
    EXPECT_TRUE(sut.perturb_synthesis(model));
}

TEST_F(SynthesisPerturberTest, ACandidateTheWriterRefusesLeavesTheModelUnchanged) {
    ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.perturb_synthesis(model));
}
