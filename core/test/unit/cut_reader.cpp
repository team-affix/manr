#include <any>
#include <memory>
#include <typeindex>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_reader.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;

struct MockFindRegion {
    MOCK_METHOD(cut_region, find_region, (const cut&), (const));
};
struct MockFindSignature {
    MOCK_METHOD(function_signature, find_signature, (const cut&, const cut_region&), (const));
};
struct MockGetRecords {
    MOCK_METHOD(std::vector<record>&, get_records, ());
};
struct MockFindEvaluations {
    MOCK_METHOD(std::vector<evaluation*>, find_evaluations, (record&, const expression*, const std::vector<node_id>&),
                (const));
};
struct MockReadRows {
    MOCK_METHOD(std::vector<cut_row>, read_rows,
                (const cut&, const cut_region&, const record&, const std::vector<evaluation*>&), (const));
};

// Two trace records. The evaluation finder gives the first two evaluations and the second one; the row reader gives
// a row per evaluation, whose freed steps name it.
struct CutReaderTest : public ::testing::Test {
    NiceMock<MockFindRegion> find_region;
    NiceMock<MockFindSignature> find_signature;
    NiceMock<MockGetRecords> get_records;
    NiceMock<MockFindEvaluations> find_evaluations;
    NiceMock<MockReadRows> read_rows;
    cut_reader<NiceMock<MockFindRegion>, NiceMock<MockFindSignature>, NiceMock<MockGetRecords>,
               NiceMock<MockFindEvaluations>, NiceMock<MockReadRows>>
        sut{find_region, find_signature, get_records, find_evaluations, read_rows};

    type int_type{.content = std::type_index(typeid(int))};
    expression read_expression{.parameter_types = {}, .root = 5, .nodes = {}};
    cut read{.expression = &read_expression, .root = 3, .frontier = {1}};
    cut_region region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true};
    function_signature signature{.parameter_types = {&int_type}, .return_type = &int_type};
    std::vector<record> records;
    evaluation first{.expression = nullptr, .arguments = {}, .records = {}};
    evaluation second{.expression = nullptr, .arguments = {}, .records = {}};
    evaluation third{.expression = nullptr, .arguments = {}, .records = {}};

    void SetUp() override {
        records.push_back(record{.output = {}, .steps = 0, .evaluations = {}});
        records.push_back(record{.output = {}, .steps = 0, .evaluations = {}});
        ON_CALL(find_region, find_region(_)).WillByDefault(Return(region));
        ON_CALL(find_signature, find_signature(_, _)).WillByDefault(Return(signature));
        ON_CALL(get_records, get_records()).WillByDefault(ReturnRef(records));
        ON_CALL(find_evaluations, find_evaluations(Ref(records[0]), _, _))
            .WillByDefault(Return(std::vector<evaluation*>{&first, &second}));
        ON_CALL(find_evaluations, find_evaluations(Ref(records[1]), _, _))
            .WillByDefault(Return(std::vector<evaluation*>{&third}));
        ON_CALL(read_rows, read_rows(_, _, _, _))
            .WillByDefault([this](const cut&, const cut_region&, const record& root,
                                  const std::vector<evaluation*>& evaluations) {
                std::vector<cut_row> rows;
                for (evaluation* const seen_in : evaluations)
                    rows.push_back(cut_row{.evaluation = seen_in, .trace_record = &root,
                                           .example = example{.inputs = {}, .output = {}},
                                           .interior_steps = name_of(seen_in)});
                return rows;
            });
    }
    size_t name_of(const evaluation* named) const {
        return named == &first ? 1 : named == &second ? 2 : 3;
    }
};

}

TEST_F(CutReaderTest, TheTracedCutHoldsTheCutItsRegionAndItsSignature) {
    EXPECT_CALL(find_region, find_region(read)).WillOnce(Return(region));
    EXPECT_CALL(find_signature, find_signature(read, region)).WillOnce(Return(signature));
    const traced_cut traced = sut.read_cut(read);
    EXPECT_EQ(traced.cut, read);
    EXPECT_EQ(traced.region, region);
    EXPECT_EQ(traced.signature, signature);
}

TEST_F(CutReaderTest, AnEmptyTraceGivesNoRows) {
    records.clear();
    EXPECT_CALL(read_rows, read_rows(_, _, _, _)).Times(0);
    EXPECT_TRUE(sut.read_cut(read).rows.empty());
}

TEST_F(CutReaderTest, EachTraceRecordsEvaluationsOutsideTheInteriorAreFound) {
    InSequence in_order;
    EXPECT_CALL(find_evaluations, find_evaluations(Ref(records[0]), &read_expression, region.interior))
        .WillOnce(Return(std::vector<evaluation*>{&first, &second}));
    EXPECT_CALL(find_evaluations, find_evaluations(Ref(records[1]), &read_expression, region.interior))
        .WillOnce(Return(std::vector<evaluation*>{&third}));
    sut.read_cut(read);
}

TEST_F(CutReaderTest, RowsAreReadOffEachTraceRecordsEvaluations) {
    EXPECT_CALL(read_rows, read_rows(read, region, Ref(records[0]), std::vector<evaluation*>{&first, &second}));
    EXPECT_CALL(read_rows, read_rows(read, region, Ref(records[1]), std::vector<evaluation*>{&third}));
    sut.read_cut(read);
}

TEST_F(CutReaderTest, TheRowsOfEveryTraceRecordAreKeptInTraceOrder) {
    const traced_cut traced = sut.read_cut(read);
    ASSERT_EQ(traced.rows.size(), 3u);
    EXPECT_EQ(traced.rows[0].evaluation, &first);
    EXPECT_EQ(traced.rows[0].trace_record, &records[0]);
    EXPECT_EQ(traced.rows[1].evaluation, &second);
    EXPECT_EQ(traced.rows[1].trace_record, &records[0]);
    EXPECT_EQ(traced.rows[2].evaluation, &third);
    EXPECT_EQ(traced.rows[2].trace_record, &records[1]);
    EXPECT_EQ(traced.rows[2].interior_steps, 3u);
}

TEST_F(CutReaderTest, ATraceRecordWithNoEvaluationsAddsNoRows) {
    ON_CALL(find_evaluations, find_evaluations(Ref(records[0]), _, _))
        .WillByDefault(Return(std::vector<evaluation*>{}));
    const traced_cut traced = sut.read_cut(read);
    ASSERT_EQ(traced.rows.size(), 1u);
    EXPECT_EQ(traced.rows[0].evaluation, &third);
}
