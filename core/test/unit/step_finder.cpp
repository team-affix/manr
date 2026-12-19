#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/step_finder.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockFindCuts {
    MOCK_METHOD(std::vector<cut>, find_cuts, (expression&), (const));
};
struct MockReadCut {
    MOCK_METHOD(traced_cut, read_cut, (const cut&), (const));
};
struct MockTransposeColumns {
    MOCK_METHOD(std::vector<example>, transpose_columns, (const example_columns&), (const));
};
struct MockDeduplicate {
    MOCK_METHOD(std::vector<example>, deduplicate, (const std::vector<example>&), (const));
};
struct MockCollectCandidates {
    MOCK_METHOD(std::vector<std::shared_ptr<const function_definition>>, collect_candidates,
                (const function_signature&, const std::vector<example>&), (const));
};
struct MockRewriteCut {
    MOCK_METHOD(std::vector<std::shared_ptr<const function_definition>>, rewrite_cut, (const traced_cut&), (const));
};
struct MockFindGain {
    MOCK_METHOD(std::optional<long long>, find_gain, (const traced_cut&, const function_definition&, expression&),
                (const));
};
struct MockFitCandidate {
    MOCK_METHOD(std::optional<replacement>, fit_candidate,
                (const traced_cut&, std::shared_ptr<const function_definition>), (const));
};
struct MockStopSearch {
    MOCK_METHOD(bool, stop_search, (), (const));
};

// The model has two cuts, rooted at 1 and 2. The cut reader gives each a two-input signature and two evaluations of
// two rows each, `seen_of(root, evaluation)`; the transposer gives their rows, whose inputs are whether the cut is
// rooted at 2 and the row's place in its evaluation, and whose output is whether it is from the second evaluation.
// The deduplicator keeps only the first row. Each cut
// proposes its candidates from `proposed` (by root); a candidate's gain is looked up by name in `gains` (none when
// absent), and the fitter fits every candidate not named in `refused`. The stopper never stops. The rewriter proposes
// nothing unless a test says so.
struct StepFinderTest : public ::testing::Test {
    NiceMock<MockFindCuts> find_cuts;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockTransposeColumns> transpose_columns;
    NiceMock<MockDeduplicate> deduplicate;
    NiceMock<MockCollectCandidates> collect_candidates;
    NiceMock<MockRewriteCut> rewrite_cut;
    NiceMock<MockFindGain> find_gain;
    NiceMock<MockFitCandidate> fit_candidate;
    NiceMock<MockStopSearch> stop_search;
    step_finder<NiceMock<MockFindCuts>, NiceMock<MockReadCut>, NiceMock<MockTransposeColumns>,
                NiceMock<MockDeduplicate>, NiceMock<MockCollectCandidates>, NiceMock<MockRewriteCut>,
                NiceMock<MockFindGain>, NiceMock<MockFitCandidate>, NiceMock<MockStopSearch>>
        sut{find_cuts,   read_cut,  transpose_columns, deduplicate, collect_candidates,
            rewrite_cut, find_gain, fit_candidate,     stop_search};

    function_signature signature{.parameter_count = 2};
    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};
    cut first_cut{.expression = &model, .root = 1, .frontier = {}};
    cut second_cut{.expression = &model, .root = 2, .frontier = {}};
    std::map<node_id, std::vector<std::shared_ptr<const function_definition>>> proposed;
    std::map<std::string, long long> gains;
    std::set<std::string> refused;
    std::vector<std::vector<example>> collected_rows;

    void SetUp() override {
        ON_CALL(find_cuts, find_cuts(_)).WillByDefault(Return(std::vector<cut>{first_cut, second_cut}));
        ON_CALL(read_cut, read_cut(_)).WillByDefault([this](const cut& read) {
            traced_cut traced{.cut = read,
                              .region = cut_region{.interior = {read.root}, .edges = {}, .reads_arguments = true},
                              .signature = signature,
                              .rows = {}};
            for (const bool second : {false, true})
                traced.rows.push_back(cut_row{.evaluation = nullptr,
                                              .trace_record = nullptr,
                                              .seen = seen_of(read.root, second),
                                              .interior_steps = 0});
            return traced;
        });
        for (const node_id root : {node_id{1}, node_id{2}})
            for (const bool second : {false, true})
                ON_CALL(transpose_columns, transpose_columns(seen_of(root, second)))
                    .WillByDefault(Return(std::vector<example>{
                        example{.inputs = {root == 2, false}, .output = second},
                        example{.inputs = {root == 2, true}, .output = second}}));
        ON_CALL(deduplicate, deduplicate(_))
            .WillByDefault([](const std::vector<example>& rows) {
                return std::vector<example>{rows.front()};
            });
        ON_CALL(collect_candidates, collect_candidates(_, _))
            .WillByDefault([this](const function_signature&, const std::vector<example>& rows) {
                collected_rows.push_back(rows);
                const node_id root = rows.front().inputs[0] ? 2 : 1;
                return proposed[root];
            });
        ON_CALL(find_gain, find_gain(_, _, _))
            .WillByDefault([this](const traced_cut&, const function_definition& candidate, expression&) {
                const bool known = gains.contains(candidate.name);
                return known ? std::optional<long long>(gains.at(candidate.name)) : std::optional<long long>();
            });
        ON_CALL(fit_candidate, fit_candidate(_, _))
            .WillByDefault([this](const traced_cut& traced, std::shared_ptr<const function_definition> candidate) {
                if (refused.contains(candidate->name)) return std::optional<replacement>();
                return std::optional<replacement>(replacement{
                    .cut = traced.cut, .region = traced.region, .candidate = std::move(candidate), .rows = {}});
            });
        ON_CALL(stop_search, stop_search()).WillByDefault(Return(false));
    }
    // What the cut rooted at `root` saw in its first or second evaluation: two rows, by column.
    static example_columns seen_of(node_id root, bool second) {
        return example_columns{.inputs = columns{.row_count = 2, .bits = {bit_column::pack({root == 2, root == 2}),
                                                                          bit_column::pack({false, true})}},
                               .output = bit_column::pack({second, second})};
    }
    std::shared_ptr<const function_definition> make_candidate(std::string name) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .parameter_count = 2, .callable = {}, .expression = nullptr});
    }
};

}

TEST_F(StepFinderTest, TheCutsAreFoundInTheModel) {
    EXPECT_CALL(find_cuts, find_cuts(Ref(model))).WillOnce(Return(std::vector<cut>{}));
    EXPECT_FALSE(sut.find_step(model).has_value());
}

TEST_F(StepFinderTest, EveryFoundCutIsRead) {
    EXPECT_CALL(read_cut, read_cut(first_cut));
    EXPECT_CALL(read_cut, read_cut(second_cut));
    sut.find_step(model);
}

TEST_F(StepFinderTest, ACutWithNoRowsIsSkipped) {
    ON_CALL(read_cut, read_cut(first_cut)).WillByDefault([this](const cut& read) {
        return traced_cut{.cut = read,
                          .region = cut_region{.interior = {1}, .edges = {}, .reads_arguments = true},
                          .signature = signature,
                          .rows = {}};
    });
    EXPECT_CALL(transpose_columns, transpose_columns(_)).Times(2);
    EXPECT_CALL(deduplicate, deduplicate(_)).Times(1);
    EXPECT_CALL(collect_candidates, collect_candidates(_, _)).Times(1);
    sut.find_step(model);
    ASSERT_EQ(collected_rows.size(), 1u);
    EXPECT_TRUE(collected_rows[0][0].inputs[0]);
}

TEST_F(StepFinderTest, TheSeenColumnsOfEveryEvaluationOfEveryCutAreTransposed) {
    for (const node_id root : {node_id{1}, node_id{2}})
        for (const bool second : {false, true})
            EXPECT_CALL(transpose_columns, transpose_columns(seen_of(root, second)))
                .WillOnce(Return(std::vector<example>{example{.inputs = {root == 2, false}, .output = second}}));
    sut.find_step(model);
}

TEST_F(StepFinderTest, TheRowsOfEveryEvaluationAreConcatenatedInOrderAndDeduplicated) {
    EXPECT_CALL(deduplicate, deduplicate(_))
        .Times(2)
        .WillRepeatedly([](const std::vector<example>& rows) {
            EXPECT_EQ(rows.size(), 4u);
            if (rows.size() != 4) return rows;
            for (size_t row = 0; row < 4; ++row) {
                EXPECT_EQ(rows[row].inputs[1], row % 2 == 1);
                EXPECT_EQ(rows[row].output, row >= 2);
            }
            return std::vector<example>{rows.front()};
        });
    sut.find_step(model);
}

TEST_F(StepFinderTest, EveryEvaluationsRowsAreCollectedWhenNoneAreAlike) {
    ON_CALL(deduplicate, deduplicate(_)).WillByDefault([](const std::vector<example>& rows) { return rows; });
    sut.find_step(model);
    ASSERT_EQ(collected_rows.size(), 2u);
    EXPECT_EQ(collected_rows[0],
              (std::vector<example>{example{.inputs = {false, false}, .output = false},
                                    example{.inputs = {false, true}, .output = false},
                                    example{.inputs = {false, false}, .output = true},
                                    example{.inputs = {false, true}, .output = true}}));
    EXPECT_EQ(collected_rows[1].size(), 4u);
}

TEST_F(StepFinderTest, CandidatesAreCollectedFromTheDeduplicatedRowsUnderTheCutsSignature) {
    EXPECT_CALL(collect_candidates, collect_candidates(signature, _)).Times(2);
    sut.find_step(model);
    ASSERT_EQ(collected_rows.size(), 2u);
    EXPECT_EQ(collected_rows[0].size(), 1u);
    EXPECT_EQ(collected_rows[1].size(), 1u);
}

TEST_F(StepFinderTest, EachCandidatesGainIsFoundForItsCutInTheModel) {
    proposed[1] = {make_candidate("a")};
    EXPECT_CALL(find_gain, find_gain(_, Ref(*proposed[1][0]), Ref(model)))
        .WillOnce([this](const traced_cut& traced, const function_definition&, expression&) {
            EXPECT_EQ(traced.cut, first_cut);
            return std::optional<long long>();
        });
    sut.find_step(model);
}

TEST_F(StepFinderTest, ACandidateWithNoGainIsNotFitted) {
    proposed[1] = {make_candidate("a")};
    EXPECT_CALL(fit_candidate, fit_candidate(_, _)).Times(0);
    EXPECT_FALSE(sut.find_step(model).has_value());
}

TEST_F(StepFinderTest, ACandidateThatGainsNothingOrLosesIsNotFitted) {
    proposed[1] = {make_candidate("a"), make_candidate("b")};
    gains["a"] = 0;
    gains["b"] = -3;
    EXPECT_CALL(fit_candidate, fit_candidate(_, _)).Times(0);
    EXPECT_FALSE(sut.find_step(model).has_value());
}

TEST_F(StepFinderTest, ACandidateThatGainsIsFittedForItsCut) {
    proposed[2] = {make_candidate("a")};
    gains["a"] = 4;
    EXPECT_CALL(fit_candidate, fit_candidate(_, proposed[2][0]))
        .WillOnce([this](const traced_cut& traced, std::shared_ptr<const function_definition> candidate) {
            EXPECT_EQ(traced.cut, second_cut);
            return std::optional<replacement>(replacement{
                .cut = traced.cut, .region = traced.region, .candidate = std::move(candidate), .rows = {}});
        });
    const std::optional<step> found = sut.find_step(model);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value().replacement.cut, second_cut);
    EXPECT_EQ(found.value().replacement.candidate, proposed[2][0]);
    EXPECT_EQ(found.value().gain, 4);
}

TEST_F(StepFinderTest, ACandidateTheFitterRefusesIsPassedOver) {
    proposed[1] = {make_candidate("a"), make_candidate("b")};
    gains["a"] = 5;
    gains["b"] = 2;
    refused.insert("a");
    const std::optional<step> found = sut.find_step(model);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value().replacement.candidate->name, "b");
    EXPECT_EQ(found.value().gain, 2);
}

TEST_F(StepFinderTest, TheCandidateThatGainsMostAcrossEveryCutIsKept) {
    proposed[1] = {make_candidate("a"), make_candidate("b")};
    proposed[2] = {make_candidate("c"), make_candidate("d")};
    gains["a"] = 2;
    gains["b"] = 6;
    gains["c"] = 3;
    gains["d"] = 1;
    const std::optional<step> found = sut.find_step(model);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value().replacement.candidate->name, "b");
    EXPECT_EQ(found.value().replacement.cut, first_cut);
    EXPECT_EQ(found.value().gain, 6);
}

TEST_F(StepFinderTest, ACandidateThatGainsNoMoreThanTheBestIsNotFitted) {
    proposed[1] = {make_candidate("a")};
    proposed[2] = {make_candidate("b"), make_candidate("c")};
    gains["a"] = 4;
    gains["b"] = 4;
    gains["c"] = 3;
    EXPECT_CALL(fit_candidate, fit_candidate(_, _)).Times(AnyNumber());
    EXPECT_CALL(fit_candidate, fit_candidate(_, proposed[1][0]));
    EXPECT_CALL(fit_candidate, fit_candidate(_, proposed[2][0])).Times(0);
    EXPECT_CALL(fit_candidate, fit_candidate(_, proposed[2][1])).Times(0);
    const std::optional<step> found = sut.find_step(model);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value().replacement.candidate->name, "a");
}

TEST_F(StepFinderTest, TheStopperIsAskedOnlyAfterAStepIsFitted) {
    proposed[1] = {make_candidate("a"), make_candidate("b")};
    gains["a"] = 3;
    refused.insert("a");
    EXPECT_CALL(stop_search, stop_search()).Times(0);
    EXPECT_FALSE(sut.find_step(model).has_value());
}

TEST_F(StepFinderTest, TheFirstFittedStepIsReturnedAtOnceWhenTheStopperStops) {
    proposed[1] = {make_candidate("a"), make_candidate("b")};
    proposed[2] = {make_candidate("c")};
    gains["a"] = 1;
    gains["b"] = 9;
    gains["c"] = 9;
    EXPECT_CALL(stop_search, stop_search()).WillOnce(Return(true));
    EXPECT_CALL(find_gain, find_gain(_, _, _)).Times(AnyNumber());
    EXPECT_CALL(find_gain, find_gain(_, Ref(*proposed[1][1]), _)).Times(0);
    EXPECT_CALL(read_cut, read_cut(_)).Times(AnyNumber());
    EXPECT_CALL(read_cut, read_cut(second_cut)).Times(0);
    const std::optional<step> found = sut.find_step(model);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value().replacement.candidate->name, "a");
    EXPECT_EQ(found.value().gain, 1);
}

TEST_F(StepFinderTest, EveryCandidateIsWeighedWhenTheStopperDoesNotStop) {
    proposed[1] = {make_candidate("a"), make_candidate("b")};
    proposed[2] = {make_candidate("c")};
    gains["a"] = 1;
    gains["b"] = 2;
    gains["c"] = 3;
    EXPECT_CALL(stop_search, stop_search()).Times(3).WillRepeatedly(Return(false));
    const std::optional<step> found = sut.find_step(model);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value().replacement.candidate->name, "c");
}

TEST_F(StepFinderTest, NothingIsFoundWhenNoCutHasACandidate) {
    EXPECT_FALSE(sut.find_step(model).has_value());
}

TEST_F(StepFinderTest, EachCutIsRewrittenFromItsTrace) {
    EXPECT_CALL(rewrite_cut, rewrite_cut(_))
        .Times(2)
        .WillRepeatedly([this](const traced_cut& traced) {
            EXPECT_EQ(traced.rows.size(), 2u);
            EXPECT_EQ(traced.signature, signature);
            return std::vector<std::shared_ptr<const function_definition>>{};
        });
    sut.find_step(model);
}

TEST_F(StepFinderTest, ARewriteIsWeighedAndFittedLikeACandidate) {
    ON_CALL(rewrite_cut, rewrite_cut(_)).WillByDefault([this](const traced_cut& traced) {
        if (traced.cut.root != 1) return std::vector<std::shared_ptr<const function_definition>>{};
        return std::vector<std::shared_ptr<const function_definition>>{make_candidate("rewrite")};
    });
    gains["rewrite"] = 4;
    const std::optional<step> found = sut.find_step(model);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value().replacement.candidate->name, "rewrite");
    EXPECT_EQ(found.value().gain, 4);
}

TEST_F(StepFinderTest, RewritesAreWeighedBeforeTheCollectedCandidates) {
    ON_CALL(rewrite_cut, rewrite_cut(_)).WillByDefault([this](const traced_cut& traced) {
        if (traced.cut.root != 1) return std::vector<std::shared_ptr<const function_definition>>{};
        return std::vector<std::shared_ptr<const function_definition>>{make_candidate("rewrite")};
    });
    proposed[1] = {make_candidate("collected")};
    gains["rewrite"] = 3;
    gains["collected"] = 3;
    const std::optional<step> found = sut.find_step(model);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found.value().replacement.candidate->name, "rewrite");
}

TEST_F(StepFinderTest, ACutWithNoRowsIsNotRewritten) {
    ON_CALL(read_cut, read_cut(_)).WillByDefault([this](const cut& read) {
        return traced_cut{.cut = read,
                          .region = cut_region{.interior = {read.root}, .edges = {}, .reads_arguments = true},
                          .signature = signature,
                          .rows = {}};
    });
    EXPECT_CALL(rewrite_cut, rewrite_cut(_)).Times(0);
    sut.find_step(model);
}
