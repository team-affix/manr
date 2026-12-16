#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_extractor.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnPointee;
using ::testing::ReturnRef;
using ::testing::Truly;

struct MockFindRegion {
    MOCK_METHOD(cut_region, find_region, (const cut&));
};
struct MockFindSignature {
    MOCK_METHOD(function_signature, find_signature, (const cut&, const cut_region&));
};
struct MockGetRecords {
    MOCK_METHOD(std::vector<record>&, get_records, ());
};
struct MockFindEvaluations {
    MOCK_METHOD(std::vector<evaluation*>, find_evaluations, (record&, const expression*, const std::vector<node_id>&));
};
struct MockReadRows {
    MOCK_METHOD(std::vector<cut_row>, read_rows,
                (const cut&, const cut_region&, const record&, const std::vector<evaluation*>&));
};
struct MockFindSlack {
    MOCK_METHOD(size_t, find_slack, (const record&));
};
struct MockExtractSyntax {
    MOCK_METHOD(extracted_cut, extract_syntax, (const cut&, const cut_region&, const function_signature&, std::string));
};
struct MockExtractRecords {
    MOCK_METHOD(void, extract_records, (const cut_row&, const cut_region&, const extracted_cut&));
};
struct MockGetSteps {
    MOCK_METHOD(size_t, get_steps, (const record&), (const));
};
struct MockSetSteps {
    MOCK_METHOD(void, set_steps, (const record&, size_t));
};

// Two trace records: three evaluations of the cut's expression, `first` and `second` under the first record and
// `third` under the second. The rows reader mock gives one row per evaluation, under the record it was handed.
struct CutExtractorTest : public ::testing::Test {
    NiceMock<MockFindRegion> find_region;
    NiceMock<MockFindSignature> find_signature;
    NiceMock<MockGetRecords> get_records;
    NiceMock<MockFindEvaluations> find_evaluations;
    NiceMock<MockReadRows> read_rows;
    NiceMock<MockFindSlack> find_slack;
    NiceMock<MockExtractSyntax> extract_syntax;
    NiceMock<MockExtractRecords> extract_records;
    NiceMock<MockGetSteps> get_steps;
    NiceMock<MockSetSteps> set_steps;
    cut_extractor<NiceMock<MockFindRegion>, NiceMock<MockFindSignature>, NiceMock<MockGetRecords>,
                  NiceMock<MockFindEvaluations>, NiceMock<MockReadRows>, NiceMock<MockFindSlack>,
                  NiceMock<MockExtractSyntax>, NiceMock<MockExtractRecords>, NiceMock<MockGetSteps>,
                  NiceMock<MockSetSteps>>
        sut{find_region, find_signature, get_records, find_evaluations, read_rows, find_slack, extract_syntax,
            extract_records, get_steps, set_steps};

    std::shared_ptr<const expression> syntax =
        std::make_shared<const expression>(expression{.parameter_count = 0, .roots = {9}, .nodes = {}});
    std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(
        function_definition{.name = "helper", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression source{.parameter_count = 0, .roots = {9}, .nodes = {}};
    std::vector<record> records = make_records();
    evaluation first{.expression = syntax, .arguments = {}, .records = {}, .owners = {}};
    evaluation second{.expression = syntax, .arguments = {}, .records = {}, .owners = {}};
    evaluation third{.expression = syntax, .arguments = {}, .records = {}, .owners = {}};
    std::vector<evaluation*> under_first{&first, &second};
    std::vector<evaluation*> under_second{&third};
    cut extracted{.expression = &source, .root = 9, .frontier = {4}};
    cut_region region{.interior = {9}, .edges = {4}, .reads_arguments = true};
    function_signature signature{.parameter_count = 1};
    extracted_cut made{.helper = helper,
                       .call = cut_call{.call_node = 200, .param_nodes = {}},
                       .copied = {{9, 100}},
                       .edge_params = {101}};

    static std::vector<record> make_records() {
        std::vector<record> made_records;
        made_records.push_back(record{.outputs = {}, .steps = 0, .evaluations = {}});
        made_records.push_back(record{.outputs = {}, .steps = 0, .evaluations = {}});
        return made_records;
    }
    void SetUp() override {
        ON_CALL(find_region, find_region(_)).WillByDefault(Return(region));
        ON_CALL(find_signature, find_signature(_, _)).WillByDefault(Return(signature));
        ON_CALL(get_records, get_records()).WillByDefault(ReturnRef(records));
        ON_CALL(find_evaluations, find_evaluations(Ref(records[0]), _, _)).WillByDefault(ReturnPointee(&under_first));
        ON_CALL(find_evaluations, find_evaluations(Ref(records[1]), _, _)).WillByDefault(ReturnPointee(&under_second));
        ON_CALL(read_rows, read_rows(_, _, _, _))
            .WillByDefault([](const cut&, const cut_region&, const record& root,
                              const std::vector<evaluation*>& evaluations) {
                std::vector<cut_row> rows;
                for (evaluation* const read : evaluations)
                    rows.push_back(cut_row{.evaluation = read, .trace_record = &root,
                                           .seen = example_columns{.inputs = {}, .output = {}},
                                           .interior_steps = 0});
                return rows;
            });
        ON_CALL(find_slack, find_slack(_)).WillByDefault(Return(10));
        ON_CALL(extract_syntax, extract_syntax(_, _, _, _)).WillByDefault(Return(made));
    }
    static ::testing::Matcher<const cut_row&> row_of(evaluation* read) {
        return Truly([read](const cut_row& row) { return row.evaluation == read; });
    }
};

}

TEST_F(CutExtractorTest, TheSyntaxIsExtractedWithTheCutsRegionSignatureAndTheName) {
    EXPECT_CALL(find_region, find_region(extracted)).WillOnce(Return(region));
    EXPECT_CALL(find_signature, find_signature(extracted, region)).WillOnce(Return(signature));
    EXPECT_CALL(extract_syntax, extract_syntax(extracted, region, signature, std::string("named")))
        .WillOnce(Return(made));
    EXPECT_EQ(sut.try_extract_cut(extracted, "named"), helper);
}

TEST_F(CutExtractorTest, EveryEvaluationOfTheCutsExpressionIsFoundUnderEveryTraceRecordSkippingNothing) {
    EXPECT_CALL(find_evaluations, find_evaluations(Ref(records[0]), &source, std::vector<node_id>{}))
        .WillOnce(Return(under_first));
    EXPECT_CALL(find_evaluations, find_evaluations(Ref(records[1]), &source, std::vector<node_id>{}))
        .WillOnce(Return(under_second));
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}

TEST_F(CutExtractorTest, RowsAreReadUnderEachTraceRecordFromTheEvaluationsFoundThere) {
    EXPECT_CALL(read_rows, read_rows(extracted, region, Ref(records[0]), under_first)).Times(1);
    EXPECT_CALL(read_rows, read_rows(extracted, region, Ref(records[1]), under_second)).Times(1);
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}

TEST_F(CutExtractorTest, EveryRowsRecordsAreExtractedInTurnAfterTheSyntax) {
    {
        InSequence ordered;
        EXPECT_CALL(extract_syntax, extract_syntax(_, _, _, _)).WillOnce(Return(made));
        EXPECT_CALL(extract_records, extract_records(row_of(&first), region, made));
        EXPECT_CALL(extract_records, extract_records(row_of(&second), region, made));
        EXPECT_CALL(extract_records, extract_records(row_of(&third), region, made));
    }
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}

TEST_F(CutExtractorTest, ATraceRecordWithExactlyOneStepPerRowIsEnough) {
    EXPECT_CALL(find_slack, find_slack(Ref(records[0]))).WillRepeatedly(Return(2 * k_call_steps));
    EXPECT_CALL(find_slack, find_slack(Ref(records[1]))).WillRepeatedly(Return(k_call_steps));
    EXPECT_CALL(extract_records, extract_records(_, _, _)).Times(3);
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}

TEST_F(CutExtractorTest, ATraceRecordWithFewerStepsThanRowsRefusesAndNothingChanges) {
    EXPECT_CALL(find_slack, find_slack(Ref(records[0]))).WillRepeatedly(Return(1));
    EXPECT_CALL(find_slack, find_slack(Ref(records[1]))).WillRepeatedly(Return(10));
    EXPECT_CALL(find_signature, find_signature(_, _)).Times(0);
    EXPECT_CALL(extract_syntax, extract_syntax(_, _, _, _)).Times(0);
    EXPECT_CALL(extract_records, extract_records(_, _, _)).Times(0);
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), nullptr);
}

TEST_F(CutExtractorTest, ATraceRecordWithNoStepLeftForItsOneRowRefuses) {
    EXPECT_CALL(find_slack, find_slack(Ref(records[1]))).WillRepeatedly(Return(0));
    EXPECT_CALL(extract_syntax, extract_syntax(_, _, _, _)).Times(0);
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), nullptr);
}

TEST_F(CutExtractorTest, ATraceRecordWithNoRowsIsNotAskedForSlack) {
    under_second.clear();
    EXPECT_CALL(find_slack, find_slack(Ref(records[0]))).WillRepeatedly(Return(10));
    EXPECT_CALL(find_slack, find_slack(Ref(records[1]))).Times(0);
    EXPECT_CALL(extract_records, extract_records(_, _, _)).Times(2);
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}

TEST_F(CutExtractorTest, AnExpressionNeverEvaluatedIsExtractedInSyntaxAlone) {
    under_first.clear();
    under_second.clear();
    EXPECT_CALL(find_slack, find_slack(_)).Times(0);
    EXPECT_CALL(extract_syntax, extract_syntax(_, _, _, _)).WillOnce(Return(made));
    EXPECT_CALL(extract_records, extract_records(_, _, _)).Times(0);
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}

TEST_F(CutExtractorTest, ATraceWithNoRecordsIsExtractedInSyntaxAlone) {
    records.clear();
    EXPECT_CALL(find_evaluations, find_evaluations(_, _, _)).Times(0);
    EXPECT_CALL(extract_syntax, extract_syntax(_, _, _, _)).WillOnce(Return(made));
    EXPECT_CALL(extract_records, extract_records(_, _, _)).Times(0);
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}

TEST_F(CutExtractorTest, EachTraceRecordTakesOneCallMoreForEachOfItsRowsAfterTheRecordsAreExtracted) {
    ON_CALL(get_steps, get_steps(Ref(records[0]))).WillByDefault(Return(30));
    ON_CALL(get_steps, get_steps(Ref(records[1]))).WillByDefault(Return(12));
    EXPECT_CALL(extract_records, extract_records(_, _, _)).Times(3);
    EXPECT_CALL(set_steps, set_steps(Ref(records[0]), 30 + 2 * k_call_steps));
    EXPECT_CALL(set_steps, set_steps(Ref(records[1]), 12 + k_call_steps));
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}

TEST_F(CutExtractorTest, TheStepsAreSetOnlyAfterEveryRowsRecordsAreExtracted) {
    under_second.clear();
    InSequence ordered;
    EXPECT_CALL(extract_records, extract_records(_, _, _)).Times(2);
    EXPECT_CALL(set_steps, set_steps(Ref(records[0]), _));
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}

TEST_F(CutExtractorTest, ARefusedExtractionChangesNoSteps) {
    ON_CALL(find_slack, find_slack(Ref(records[0]))).WillByDefault(Return(1));
    EXPECT_CALL(set_steps, set_steps(_, _)).Times(0);
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), nullptr);
}

TEST_F(CutExtractorTest, ATraceRecordWithNoRowsKeepsItsSteps) {
    under_second.clear();
    EXPECT_CALL(set_steps, set_steps(Ref(records[0]), _)).Times(1);
    EXPECT_CALL(set_steps, set_steps(Ref(records[1]), _)).Times(0);
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}
