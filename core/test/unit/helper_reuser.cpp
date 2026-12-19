#include <cstddef>
#include <memory>
#include <optional>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/helper_reuser.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;

using definitions_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockGetHelpers {
    MOCK_METHOD(const definitions_t&, get_helpers, (), (const));
};
struct MockMakeCut {
    MOCK_METHOD(std::optional<cut>, make_cut, (expression&));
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
struct MockSynthesize {
    MOCK_METHOD(definitions_t, synthesize, (const function_signature&, const std::vector<example>&));
};
struct MockFindGain {
    MOCK_METHOD(std::optional<long long>, find_gain, (const traced_cut&, const function_definition&), (const));
};
struct MockTryWriteCandidate {
    MOCK_METHOD(bool, try_write_candidate, (const traced_cut&, std::shared_ptr<const function_definition>));
};

using reuser_t = helper_reuser<NiceMock<MockGetHelpers>, NiceMock<MockMakeCut>, NiceMock<MockReadCut>,
                               NiceMock<MockTransposeColumns>, NiceMock<MockDeduplicate>, NiceMock<MockSynthesize>,
                               NiceMock<MockFindGain>, NiceMock<MockTryWriteCandidate>>;

// The model has one helper, and three cuts are tried. Each cut made is rooted at 1 and read with one input over two
// evaluations: the first sees two rows, the second one row like the first, so the rows transposed from both are three,
// two alike; the deduplicator keeps the first two. The synthesizer proposes two candidates, each with a gain of
// 1, and every write succeeds.
struct HelperReuserTest : public ::testing::Test {
    NiceMock<MockGetHelpers> get_helpers;
    NiceMock<MockMakeCut> make_cut;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockTransposeColumns> transpose_columns;
    NiceMock<MockDeduplicate> deduplicate;
    NiceMock<MockSynthesize> synthesize;
    NiceMock<MockFindGain> find_gain;
    NiceMock<MockTryWriteCandidate> try_write_candidate;
    reuser_t sut{get_helpers, make_cut,   read_cut,  transpose_columns, deduplicate,
                 synthesize,  find_gain,  try_write_candidate, 3};

    std::shared_ptr<const function_definition> helper = make_named("helper");
    std::shared_ptr<const function_definition> first_candidate = make_named("first");
    std::shared_ptr<const function_definition> second_candidate = make_named("second");
    definitions_t helpers{helper};
    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};
    cut made{.expression = &model, .root = 1, .frontier = {}};
    example first_row{.inputs = {true}, .output = false};
    example second_row{.inputs = {false}, .output = true};
    example_columns first_seen{.inputs = columns{.row_count = 2, .bits = {bit_column::pack({true, false})}},
                               .output = bit_column::pack({false, true})};
    example_columns second_seen{.inputs = columns{.row_count = 1, .bits = {bit_column::pack({true})}},
                                .output = bit_column::pack({false})};
    traced_cut traced{.cut = made,
                      .region = cut_region{.interior = {1}, .edges = {}, .reads_arguments = true},
                      .signature = function_signature{.parameter_count = 1},
                      .rows = {cut_row{.evaluation = nullptr, .trace_record = nullptr, .seen = first_seen,
                                       .interior_steps = 1},
                               cut_row{.evaluation = nullptr, .trace_record = nullptr, .seen = second_seen,
                                       .interior_steps = 1}}};

    static std::shared_ptr<const function_definition> make_named(const char* name) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .parameter_count = 1, .callable = {}, .expression = nullptr});
    }
    void SetUp() override {
        ON_CALL(get_helpers, get_helpers()).WillByDefault(ReturnRef(helpers));
        ON_CALL(make_cut, make_cut(_)).WillByDefault(Return(made));
        ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
        ON_CALL(transpose_columns, transpose_columns(first_seen))
            .WillByDefault(Return(std::vector<example>{first_row, second_row}));
        ON_CALL(transpose_columns, transpose_columns(second_seen))
            .WillByDefault(Return(std::vector<example>{first_row}));
        ON_CALL(deduplicate, deduplicate(_)).WillByDefault(Return(std::vector<example>{first_row, second_row}));
        ON_CALL(synthesize, synthesize(_, _)).WillByDefault(Return(definitions_t{first_candidate, second_candidate}));
        ON_CALL(find_gain, find_gain(_, _)).WillByDefault(Return(std::optional<long long>(1)));
        ON_CALL(try_write_candidate, try_write_candidate(_, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(HelperReuserTest, TheDefaultCutCountIsThirtyTwo) {
    EXPECT_EQ(k_core_default_reuse_cuts, 32u);
}

TEST_F(HelperReuserTest, AModelWithNoHelpersIsLeftAloneAndNoCutIsMade) {
    helpers.clear();
    EXPECT_CALL(make_cut, make_cut(_)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(0);
    EXPECT_FALSE(sut.try_reuse_helpers(model));
}

TEST_F(HelperReuserTest, AsManyCutsAsTheCutCountAreMadeOfTheModel) {
    EXPECT_CALL(make_cut, make_cut(Ref(model))).Times(3);
    sut.try_reuse_helpers(model);
}

TEST_F(HelperReuserTest, ACutNotMadeIsSkippedAndCountsAsTried) {
    EXPECT_CALL(make_cut, make_cut(_))
        .WillOnce(Return(std::nullopt))
        .WillOnce(Return(made))
        .WillOnce(Return(std::nullopt));
    EXPECT_CALL(read_cut, read_cut(made)).Times(1);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(1);
    EXPECT_TRUE(sut.try_reuse_helpers(model));
}

TEST_F(HelperReuserTest, ACutWithNoRowsIsSkipped) {
    traced.rows.clear();
    ON_CALL(read_cut, read_cut(_)).WillByDefault(Return(traced));
    EXPECT_CALL(read_cut, read_cut(_)).Times(3);
    EXPECT_CALL(transpose_columns, transpose_columns(_)).Times(0);
    EXPECT_CALL(deduplicate, deduplicate(_)).Times(0);
    EXPECT_CALL(synthesize, synthesize(_, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(0);
    EXPECT_FALSE(sut.try_reuse_helpers(model));
}

TEST_F(HelperReuserTest, TheSeenColumnsOfEveryEvaluationAreTransposed) {
    EXPECT_CALL(transpose_columns, transpose_columns(first_seen))
        .Times(3)
        .WillRepeatedly(Return(std::vector<example>{first_row, second_row}));
    EXPECT_CALL(transpose_columns, transpose_columns(second_seen))
        .Times(3)
        .WillRepeatedly(Return(std::vector<example>{first_row}));
    sut.try_reuse_helpers(model);
}

TEST_F(HelperReuserTest, TheRowsOfEveryEvaluationAreConcatenatedInOrderBeforeDeduplication) {
    EXPECT_CALL(deduplicate, deduplicate(Eq(std::vector<example>{first_row, second_row, first_row})))
        .Times(3)
        .WillRepeatedly(Return(std::vector<example>{first_row, second_row}));
    sut.try_reuse_helpers(model);
}

TEST_F(HelperReuserTest, CandidatesAreSynthesizedFromTheCutsSignatureAndItsDeduplicatedRows) {
    EXPECT_CALL(deduplicate, deduplicate(Eq(std::vector<example>{first_row, second_row, first_row})))
        .Times(3)
        .WillRepeatedly(Return(std::vector<example>{second_row}));
    EXPECT_CALL(synthesize, synthesize(function_signature{.parameter_count = 1}, Eq(std::vector<example>{second_row})))
        .Times(3)
        .WillRepeatedly(Return(definitions_t{first_candidate}));
    sut.try_reuse_helpers(model);
}

TEST_F(HelperReuserTest, TheGainOfACandidateIsFoundOnTheTracedCut) {
    EXPECT_CALL(find_gain, find_gain(_, _)).Times(3).WillRepeatedly([this](const traced_cut& weighed,
                                                                             const function_definition& candidate) {
        EXPECT_EQ(weighed.cut, traced.cut);
        EXPECT_EQ(&candidate, first_candidate.get());
        return std::optional<long long>(1);
    });
    sut.try_reuse_helpers(model);
}

TEST_F(HelperReuserTest, TheFirstShrinkingCandidateIsWrittenAndTheNextCutIsTried) {
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, first_candidate)).Times(3).WillRepeatedly(Return(true));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, second_candidate)).Times(0);
    EXPECT_TRUE(sut.try_reuse_helpers(model));
}

TEST_F(HelperReuserTest, TheCandidateWrittenIsTriedOnTheTracedCut) {
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, first_candidate))
        .Times(3)
        .WillRepeatedly([this](const traced_cut& written, std::shared_ptr<const function_definition>) {
            EXPECT_EQ(written.cut, traced.cut);
            return true;
        });
    sut.try_reuse_helpers(model);
}

TEST_F(HelperReuserTest, ACandidateWithNoGainIsNotWrittenAndTheNextIsTried) {
    ON_CALL(find_gain, find_gain(_, _))
        .WillByDefault([this](const traced_cut&, const function_definition& candidate) {
            const bool first = &candidate == first_candidate.get();
            return std::optional<long long>(first ? 0 : 1);
        });
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, first_candidate)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, second_candidate)).Times(3);
    EXPECT_TRUE(sut.try_reuse_helpers(model));
}

TEST_F(HelperReuserTest, ACandidateThatGrowsTheModelIsNotWritten) {
    ON_CALL(find_gain, find_gain(_, _)).WillByDefault(Return(std::optional<long long>(-2)));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(0);
    EXPECT_FALSE(sut.try_reuse_helpers(model));
}

TEST_F(HelperReuserTest, ACandidateWithNoGainFoundIsNotWritten) {
    ON_CALL(find_gain, find_gain(_, _)).WillByDefault(Return(std::nullopt));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(0);
    EXPECT_FALSE(sut.try_reuse_helpers(model));
}

TEST_F(HelperReuserTest, ARefusedWriteTriesTheNextCandidate) {
    InSequence order;
    for (size_t tried = 0; tried < 3; ++tried) {
        EXPECT_CALL(try_write_candidate, try_write_candidate(_, first_candidate)).WillOnce(Return(false));
        EXPECT_CALL(try_write_candidate, try_write_candidate(_, second_candidate)).WillOnce(Return(true));
    }
    EXPECT_TRUE(sut.try_reuse_helpers(model));
}

TEST_F(HelperReuserTest, NoWriteAcrossEveryCutLeavesTheModelUnchanged) {
    ON_CALL(try_write_candidate, try_write_candidate(_, _)).WillByDefault(Return(false));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(6);
    EXPECT_FALSE(sut.try_reuse_helpers(model));
}

TEST_F(HelperReuserTest, OneWriteOnAnyCutChangesTheModel) {
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _))
        .WillOnce(Return(false))
        .WillOnce(Return(false))
        .WillOnce(Return(false))
        .WillOnce(Return(false))
        .WillOnce(Return(true));
    EXPECT_TRUE(sut.try_reuse_helpers(model));
}

TEST_F(HelperReuserTest, NoCandidateWritesNothing) {
    ON_CALL(synthesize, synthesize(_, _)).WillByDefault(Return(definitions_t{}));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(0);
    EXPECT_FALSE(sut.try_reuse_helpers(model));
}
