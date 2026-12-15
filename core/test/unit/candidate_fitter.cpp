#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/candidate_fitter.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockDetectCycle {
    MOCK_METHOD(bool, detect_cycle, (const function_definition&, const expression*), (const));
};
struct MockFindSlack {
    MOCK_METHOD(size_t, find_slack, (const record&), (const));
};
struct MockFitExample {
    MOCK_METHOD(std::optional<record>, fit_example, (const function_definition&, const example&, size_t&), (const));
};
struct MockFindEvaluations {
    MOCK_METHOD(std::vector<evaluation*>, find_evaluations, (record&, const expression*, const std::vector<node_id>&),
                (const));
};
struct MockReadRows {
    MOCK_METHOD(std::vector<cut_row>, read_rows,
                (const cut&, const cut_region&, const record&, const std::vector<evaluation*>&), (const));
};

// Two trace records: the first, with slack 10, holds rows 1 and 2, which free 4 and 6 steps; the second, with slack
// 20, holds row 3, which frees 5. A row's example has its name in three bits as its inputs, low bit first, and
// whether the name is even as its output. The
// example fitter records each name and the counter it was handed, spends 3 steps, and gives a record whose output is
// the example's. No call evaluates the cut's expression unless a test says so.
struct CandidateFitterTest : public ::testing::Test {
    NiceMock<MockDetectCycle> detect_cycle;
    NiceMock<MockFindSlack> find_slack;
    NiceMock<MockFitExample> fit_example;
    NiceMock<MockFindEvaluations> find_evaluations;
    NiceMock<MockReadRows> read_rows;
    candidate_fitter<NiceMock<MockDetectCycle>, NiceMock<MockFindSlack>, NiceMock<MockFitExample>,
                     NiceMock<MockFindEvaluations>, NiceMock<MockReadRows>>
        sut{detect_cycle, find_slack, fit_example, find_evaluations, read_rows};

    function_signature signature{.parameter_count = 3};
    std::shared_ptr<const function_definition> candidate = std::make_shared<const function_definition>(
        function_definition{.name = "candidate", .parameter_count = 3, .callable = {}, .expression = nullptr});
    expression cut_expression{.parameter_count = 3, .roots = {9}, .nodes = {}};
    record first_root{.output = {}, .steps = 0, .evaluations = {}};
    record second_root{.output = {}, .steps = 0, .evaluations = {}};
    evaluation first_evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    evaluation second_evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    evaluation third_evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    traced_cut traced{.cut = cut{.expression = &cut_expression, .root = 9, .frontier = {}},
                      .region = cut_region{.interior = {9}, .edges = {}, .reads_arguments = true},
                      .signature = signature,
                      .rows = {}};
    std::vector<int> fitted_names;
    std::vector<size_t> counters;

    void SetUp() override {
        traced.rows.push_back(make_row(&first_evaluation, &first_root, 1, 4));
        traced.rows.push_back(make_row(&second_evaluation, &first_root, 2, 6));
        traced.rows.push_back(make_row(&third_evaluation, &second_root, 3, 5));
        ON_CALL(detect_cycle, detect_cycle(_, _)).WillByDefault(Return(false));
        ON_CALL(find_slack, find_slack(Ref(first_root))).WillByDefault(Return(10));
        ON_CALL(find_slack, find_slack(Ref(second_root))).WillByDefault(Return(20));
        ON_CALL(fit_example, fit_example(_, _, _))
            .WillByDefault([this](const function_definition&, const example& seen, size_t& remaining_steps) {
                fitted_names.push_back(read_name(seen));
                counters.push_back(remaining_steps);
                remaining_steps -= 3;
                return std::optional<record>(record{.output = seen.output, .steps = 1, .evaluations = {}});
            });
        ON_CALL(find_evaluations, find_evaluations(_, _, _)).WillByDefault(Return(std::vector<evaluation*>{}));
        ON_CALL(read_rows, read_rows(_, _, _, _)).WillByDefault(Return(std::vector<cut_row>{}));
    }
    static cut_row make_row(evaluation* seen_in, const record* root, int name, size_t interior_steps) {
        return cut_row{.evaluation = seen_in,
                       .trace_record = root,
                       .example = example{.inputs = {(name & 1) != 0, (name & 2) != 0, (name & 4) != 0},
                                          .output = name % 2 == 0},
                       .interior_steps = interior_steps};
    }
    static int read_name(const example& seen) {
        return (seen.inputs[0] ? 1 : 0) + (seen.inputs[1] ? 2 : 0) + (seen.inputs[2] ? 4 : 0);
    }
    // The call fitted on the row named `name` evaluates the cut's expression once more, in `made`, and the row
    // reader reads one row off it per name in `nested_names`, each freeing `interior_steps`.
    void nest_rows(int name, std::unique_ptr<evaluation>& made, std::vector<int> nested_names, size_t interior_steps) {
        evaluation* const nested_evaluation = made.get();
        ON_CALL(fit_example, fit_example(_, _, _))
            .WillByDefault([this, name, &made](const function_definition&, const example& seen,
                                                size_t& remaining_steps) {
                fitted_names.push_back(read_name(seen));
                counters.push_back(remaining_steps);
                remaining_steps -= 3;
                record call{.output = seen.output, .steps = 1, .evaluations = {}};
                if (read_name(seen) == name) call.evaluations.push_back(std::move(made));
                return std::optional<record>(std::move(call));
            });
        ON_CALL(find_evaluations, find_evaluations(_, &cut_expression, traced.region.interior))
            .WillByDefault([nested_evaluation](record& from, const expression*, const std::vector<node_id>&) {
                const bool made_here = !from.evaluations.empty() && from.evaluations[0].get() == nested_evaluation;
                return made_here ? std::vector<evaluation*>{nested_evaluation} : std::vector<evaluation*>{};
            });
        ON_CALL(read_rows, read_rows(traced.cut, traced.region, _, std::vector<evaluation*>{nested_evaluation}))
            .WillByDefault([nested_names, interior_steps](const cut&, const cut_region&, const record& root,
                                                       const std::vector<evaluation*>& evaluations) {
                std::vector<cut_row> rows;
                for (const int nested_name : nested_names)
                    rows.push_back(make_row(evaluations[0], &root, nested_name, interior_steps));
                return rows;
            });
    }
};

}

TEST_F(CandidateFitterTest, ACandidateTakingAnotherNumberOfInputsThanTheCutIsRefusedUnfitted) {
    const std::shared_ptr<const function_definition> other = std::make_shared<const function_definition>(
        function_definition{.name = "other", .parameter_count = 2, .callable = {}, .expression = nullptr});
    EXPECT_CALL(detect_cycle, detect_cycle(_, _)).Times(0);
    EXPECT_CALL(fit_example, fit_example(_, _, _)).Times(0);
    EXPECT_FALSE(sut.fit_candidate(traced, other).has_value());
}

TEST_F(CandidateFitterTest, ACandidateThatWouldMakeACycleIsRefusedUnfitted) {
    EXPECT_CALL(detect_cycle, detect_cycle(Ref(*candidate), &cut_expression)).WillOnce(Return(true));
    EXPECT_CALL(fit_example, fit_example(_, _, _)).Times(0);
    EXPECT_FALSE(sut.fit_candidate(traced, candidate).has_value());
}

TEST_F(CandidateFitterTest, TheCandidateIsFittedOnWhatEveryRowSawInOrder) {
    EXPECT_CALL(fit_example, fit_example(Ref(*candidate), _, _)).Times(3);
    ASSERT_TRUE(sut.fit_candidate(traced, candidate).has_value());
    EXPECT_EQ(fitted_names, (std::vector<int>{1, 2, 3}));
}

TEST_F(CandidateFitterTest, ACutWithNoRowsIsFittedWithoutCallingTheCandidate) {
    traced.rows.clear();
    EXPECT_CALL(find_slack, find_slack(_)).Times(0);
    EXPECT_CALL(fit_example, fit_example(_, _, _)).Times(0);
    const std::optional<replacement> fitted = sut.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_TRUE(fitted.value().rows.empty());
}

TEST_F(CandidateFitterTest, TheReplacementHoldsTheCutTheCandidateAndEachRowsCallRecord) {
    const std::optional<replacement> fitted = sut.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_EQ(fitted.value().cut, traced.cut);
    EXPECT_EQ(fitted.value().region, traced.region);
    EXPECT_EQ(fitted.value().candidate, candidate);
    ASSERT_EQ(fitted.value().rows.size(), 3u);
    EXPECT_EQ(fitted.value().rows[0].evaluation, &first_evaluation);
    EXPECT_EQ(fitted.value().rows[1].evaluation, &second_evaluation);
    EXPECT_EQ(fitted.value().rows[2].evaluation, &third_evaluation);
    EXPECT_FALSE(fitted.value().rows[0].call.output);
    EXPECT_TRUE(fitted.value().rows[1].call.output);
    EXPECT_EQ(fitted.value().rows[1].call.steps, 1u);
}

TEST_F(CandidateFitterTest, EachTraceRecordsCounterStartsAtItsSlackPlusTheFreedStepsOfAllItsRows) {
    ASSERT_TRUE(sut.fit_candidate(traced, candidate).has_value());
    EXPECT_EQ(counters, (std::vector<size_t>{20, 17, 25}));
}

TEST_F(CandidateFitterTest, EachTraceRecordsSlackIsFoundOnce) {
    traced.rows.push_back(make_row(&third_evaluation, &second_root, 4, 0));
    EXPECT_CALL(find_slack, find_slack(Ref(first_root))).WillOnce(Return(10));
    EXPECT_CALL(find_slack, find_slack(Ref(second_root))).WillOnce(Return(20));
    ASSERT_TRUE(sut.fit_candidate(traced, candidate).has_value());
    EXPECT_EQ(counters, (std::vector<size_t>{20, 17, 25, 22}));
}

TEST_F(CandidateFitterTest, ARowTheCandidateDoesNotFitRefusesItAndStopsTheFitting) {
    ON_CALL(fit_example, fit_example(_, _, _))
        .WillByDefault([this](const function_definition&, const example& seen, size_t&) {
            fitted_names.push_back(read_name(seen));
            const bool fits = read_name(seen) != 2;
            return fits ? std::optional<record>(record{.output = seen.output, .steps = 1, .evaluations = {}})
                        : std::optional<record>();
        });
    EXPECT_FALSE(sut.fit_candidate(traced, candidate).has_value());
    EXPECT_EQ(fitted_names, (std::vector<int>{1, 2}));
}

TEST_F(CandidateFitterTest, TheCandidatesCallIsSearchedForEvaluationsOfTheCutsExpressionOutsideItsInterior) {
    EXPECT_CALL(find_evaluations, find_evaluations(_, &cut_expression, traced.region.interior)).Times(3);
    EXPECT_CALL(read_rows, read_rows(traced.cut, traced.region, Ref(first_root), std::vector<evaluation*>{}))
        .Times(2);
    EXPECT_CALL(read_rows, read_rows(traced.cut, traced.region, Ref(second_root), std::vector<evaluation*>{}))
        .Times(1);
    ASSERT_TRUE(sut.fit_candidate(traced, candidate).has_value());
}

TEST_F(CandidateFitterTest, ARowFoundInTheCandidatesCallIsFittedRightAfterItWithItsFreedStepsRefunded) {
    std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
        evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}});
    nest_rows(1, made, {4}, 7);
    ASSERT_TRUE(sut.fit_candidate(traced, candidate).has_value());
    EXPECT_EQ(fitted_names, (std::vector<int>{1, 4, 2, 3}));
    EXPECT_EQ(counters, (std::vector<size_t>{20, 24, 21, 25}));
}

TEST_F(CandidateFitterTest, EachNestedRowsRefundComesJustBeforeItIsFitted) {
    std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
        evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}});
    nest_rows(2, made, {4, 5}, 7);
    ASSERT_TRUE(sut.fit_candidate(traced, candidate).has_value());
    EXPECT_EQ(fitted_names, (std::vector<int>{1, 2, 4, 5, 3}));
    EXPECT_EQ(counters, (std::vector<size_t>{20, 17, 21, 25, 25}));
}

TEST_F(CandidateFitterTest, NestedRowsComeOutAfterTheRowWhoseCallMadeThem) {
    std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
        evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}});
    evaluation* const nested_evaluation = made.get();
    nest_rows(1, made, {4}, 7);
    const std::optional<replacement> fitted = sut.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    ASSERT_EQ(fitted.value().rows.size(), 4u);
    EXPECT_EQ(fitted.value().rows[0].evaluation, &first_evaluation);
    EXPECT_EQ(fitted.value().rows[1].evaluation, nested_evaluation);
    EXPECT_EQ(fitted.value().rows[2].evaluation, &second_evaluation);
    EXPECT_EQ(fitted.value().rows[3].evaluation, &third_evaluation);
    EXPECT_FALSE(fitted.value().rows[0].call.output);
    EXPECT_TRUE(fitted.value().rows[1].call.output);
}

TEST_F(CandidateFitterTest, TheReplacementOwnsTheEvaluationsTheCandidatesCallsMade) {
    std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
        evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}});
    evaluation* const nested_evaluation = made.get();
    nest_rows(1, made, {4}, 7);
    const std::optional<replacement> fitted = sut.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    ASSERT_EQ(fitted.value().rows[0].call.evaluations.size(), 1u);
    EXPECT_EQ(fitted.value().rows[0].call.evaluations[0].get(), nested_evaluation);
}

TEST_F(CandidateFitterTest, ANestedRowTheCandidateDoesNotFitRefusesIt) {
    std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
        evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}});
    nest_rows(1, made, {4}, 7);
    ON_CALL(fit_example, fit_example(_, _, _))
        .WillByDefault([this, &made](const function_definition&, const example& seen, size_t&) {
            const int name = read_name(seen);
            fitted_names.push_back(name);
            record call{.output = seen.output, .steps = 1, .evaluations = {}};
            if (name == 1) call.evaluations.push_back(std::move(made));
            return name == 4 ? std::optional<record>() : std::optional<record>(std::move(call));
        });
    EXPECT_FALSE(sut.fit_candidate(traced, candidate).has_value());
    EXPECT_EQ(fitted_names, (std::vector<int>{1, 4}));
}

TEST_F(CandidateFitterTest, ACandidateThatOnlyFitsOnceRefundedIsRefused) {
    std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
        evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}});
    nest_rows(1, made, {4}, 50);
    ON_CALL(fit_example, fit_example(_, _, _))
        .WillByDefault([this, &made](const function_definition&, const example& seen, size_t& remaining_steps) {
            const int name = read_name(seen);
            counters.push_back(remaining_steps);
            record call{.output = seen.output, .steps = 1, .evaluations = {}};
            if (name == 1) call.evaluations.push_back(std::move(made));
            const bool enough = remaining_steps >= 30;
            return enough ? std::optional<record>(std::move(call)) : std::optional<record>();
        });
    EXPECT_FALSE(sut.fit_candidate(traced, candidate).has_value());
    EXPECT_EQ(counters, (std::vector<size_t>{20}));
}

TEST_F(CandidateFitterTest, EachReplacementRowKeepsTheTraceRecordItsRowIsUnder) {
    const std::optional<replacement> fitted = sut.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    ASSERT_EQ(fitted.value().rows.size(), 3u);
    EXPECT_EQ(fitted.value().rows[0].trace_record, &first_root);
    EXPECT_EQ(fitted.value().rows[1].trace_record, &first_root);
    EXPECT_EQ(fitted.value().rows[2].trace_record, &second_root);
}

TEST_F(CandidateFitterTest, ANestedReplacementRowKeepsTheTraceRecordOfTheRowWhoseCallMadeIt) {
    std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
        evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}});
    nest_rows(3, made, {4}, 7);
    const std::optional<replacement> fitted = sut.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    ASSERT_EQ(fitted.value().rows.size(), 4u);
    EXPECT_EQ(fitted.value().rows[3].trace_record, &second_root);
}
