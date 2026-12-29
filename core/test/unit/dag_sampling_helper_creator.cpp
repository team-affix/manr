#include <cstddef>
#include <optional>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_sampling_helper_creator.hpp"
#include "value_objects/dag_usage.hpp"

namespace {

using ::testing::_;
using ::testing::Field;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using usages_t = std::vector<dag_usage>;

struct MockMakeCut0 {
    MOCK_METHOD(std::optional<dag_cut>, make_cut, (expression&));
};
struct MockMakeCut1 {
    MOCK_METHOD(std::optional<dag_cut>, make_cut, (expression&));
};
struct MockReadCut {
    MOCK_METHOD(traced_cut, read_cut, (const cut&));
};
struct MockDetectOverlap {
    MOCK_METHOD(bool, detect_overlap, (const traced_cut&, const traced_cut&));
};
struct MockTryShareHelper {
    MOCK_METHOD(bool, try_share_helper, (const traced_cut&, const usages_t&, const traced_cut&, const usages_t&));
};

using creator_t = dag_sampling_helper_creator<NiceMock<MockMakeCut0>, NiceMock<MockMakeCut1>, NiceMock<MockReadCut>,
                                              NiceMock<MockDetectOverlap>, NiceMock<MockTryShareHelper>>;

// The cut drawn is rooted at 1 in `model`; every cut sampled is rooted at 10 in `helper_context` unless a test says
// otherwise. Each is read with three interior nodes, two inputs and one row, so each could be the other's partner;
// they do not overlap, and nothing can be shared. Three cuts are sampled at most.
struct DagSamplingHelperCreatorTest : public ::testing::Test {
    NiceMock<MockMakeCut0> make_cut0;
    NiceMock<MockMakeCut1> make_cut1;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockDetectOverlap> detect_overlap;
    NiceMock<MockTryShareHelper> try_share_helper;
    creator_t sut{make_cut0, make_cut1, read_cut, detect_overlap, try_share_helper, 3};

    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};
    expression helper_context{.parameter_count = 2, .roots = {10}, .nodes = {}};
    cut drawn_cut{.expression = &model, .root = 1, .frontier = {4, 5}};
    cut sampled_cut{.expression = &helper_context, .root = 10, .frontier = {13, 14}};
    cut other_cut{.expression = &model, .root = 20, .frontier = {23, 24}};
    usages_t drawn_usages{dag_usage{.parent = 7, .slot = 1}};
    usages_t sampled_usages{dag_usage{.parent = 9, .slot = 0}};
    dag_cut drawn{.cut = drawn_cut, .usages = drawn_usages};
    dag_cut sampled{.cut = sampled_cut, .usages = sampled_usages};
    dag_cut other{.cut = other_cut, .usages = {}};

    static traced_cut make_traced(const cut& read, size_t interior_count, size_t input_count, size_t row_count) {
        traced_cut traced{.cut = read,
                          .region = cut_region{.interior = {}, .edges = read.frontier, .reads_arguments = false},
                          .signature = function_signature{.parameter_count = input_count},
                          .rows = {}};
        for (size_t inside = 0; inside < interior_count; ++inside)
            traced.region.interior.push_back(read.root + inside);
        for (size_t row = 0; row < row_count; ++row)
            traced.rows.push_back(cut_row{.evaluation = nullptr,
                                          .trace_record = nullptr,
                                          .seen = example_columns{.inputs = columns{.row_count = 0, .bits = {}},
                                                                  .output = bit_column::pack({})},
                                          .interior_steps = 0});
        return traced;
    }

    void SetUp() override {
        ON_CALL(make_cut0, make_cut(_)).WillByDefault(Return(drawn));
        ON_CALL(make_cut1, make_cut(_)).WillByDefault(Return(sampled));
        ON_CALL(read_cut, read_cut(_)).WillByDefault([](const cut& read) { return make_traced(read, 3, 2, 1); });
        ON_CALL(detect_overlap, detect_overlap(_, _)).WillByDefault(Return(false));
        ON_CALL(try_share_helper, try_share_helper(_, _, _, _)).WillByDefault(Return(false));
    }
};

}

TEST_F(DagSamplingHelperCreatorTest, AHundredPartnersAreSampledUnlessToldOtherwise) {
    EXPECT_EQ(k_core_default_partner_samples, 100u);
}

TEST_F(DagSamplingHelperCreatorTest, AModelWithNoCutIsLeftAloneAndNothingIsSampled) {
    EXPECT_CALL(make_cut0, make_cut(Ref(model))).WillOnce(Return(std::nullopt));
    EXPECT_CALL(make_cut1, make_cut(_)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(DagSamplingHelperCreatorTest, ADrawnCutOfFewerThanThreeNodesSamplesNothing) {
    ON_CALL(read_cut, read_cut(drawn_cut)).WillByDefault(Return(make_traced(drawn_cut, 2, 2, 1)));
    EXPECT_CALL(make_cut1, make_cut(_)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(DagSamplingHelperCreatorTest, ADrawnCutWithNoRowsSamplesNothing) {
    ON_CALL(read_cut, read_cut(drawn_cut)).WillByDefault(Return(make_traced(drawn_cut, 3, 2, 0)));
    EXPECT_CALL(make_cut1, make_cut(_)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(DagSamplingHelperCreatorTest, AsManyCutsAreSampledAsToldWhenNoneCanShare) {
    EXPECT_CALL(make_cut1, make_cut(Ref(model))).Times(3).WillRepeatedly(Return(sampled));
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(DagSamplingHelperCreatorTest, WhenNoCutCanBeSampledTheSamplingEnds) {
    EXPECT_CALL(make_cut1, make_cut(_)).WillOnce(Return(std::nullopt));
    EXPECT_CALL(try_share_helper, try_share_helper(_, _, _, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(DagSamplingHelperCreatorTest, ASampledCutIsTriedAsTheHelperFirstThenTheDrawnCutIs) {
    const InSequence sequence;
    EXPECT_CALL(try_share_helper, try_share_helper(Field(&traced_cut::cut, sampled_cut), sampled_usages,
                                                   Field(&traced_cut::cut, drawn_cut), drawn_usages))
        .WillOnce(Return(false));
    EXPECT_CALL(try_share_helper, try_share_helper(Field(&traced_cut::cut, drawn_cut), drawn_usages,
                                                   Field(&traced_cut::cut, sampled_cut), sampled_usages))
        .WillOnce(Return(true));
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(DagSamplingHelperCreatorTest, TheSamplingEndsAtTheFirstCutThatShares) {
    EXPECT_CALL(make_cut1, make_cut(_)).Times(2).WillRepeatedly(Return(sampled));
    EXPECT_CALL(try_share_helper, try_share_helper(_, _, _, _))
        .WillOnce(Return(false))
        .WillOnce(Return(false))
        .WillOnce(Return(true));
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(DagSamplingHelperCreatorTest, ASampledCutOfFewerThanThreeNodesIsPassedOver) {
    ON_CALL(read_cut, read_cut(sampled_cut)).WillByDefault(Return(make_traced(sampled_cut, 2, 2, 1)));
    EXPECT_CALL(try_share_helper, try_share_helper(_, _, _, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(DagSamplingHelperCreatorTest, ASampledCutWithNoRowsIsPassedOver) {
    ON_CALL(read_cut, read_cut(sampled_cut)).WillByDefault(Return(make_traced(sampled_cut, 3, 2, 0)));
    EXPECT_CALL(try_share_helper, try_share_helper(_, _, _, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(DagSamplingHelperCreatorTest, ASampledCutOfAnotherInputCountIsPassedOver) {
    ON_CALL(read_cut, read_cut(sampled_cut)).WillByDefault(Return(make_traced(sampled_cut, 3, 4, 1)));
    EXPECT_CALL(try_share_helper, try_share_helper(_, _, _, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(DagSamplingHelperCreatorTest, ASampledCutThatOverlapsTheDrawnCutIsPassedOver) {
    EXPECT_CALL(detect_overlap,
                detect_overlap(Field(&traced_cut::cut, drawn_cut), Field(&traced_cut::cut, sampled_cut)))
        .Times(3)
        .WillRepeatedly(Return(true));
    EXPECT_CALL(try_share_helper, try_share_helper(_, _, _, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(DagSamplingHelperCreatorTest, ACutPassedOverDoesNotEndTheSampling) {
    EXPECT_CALL(make_cut1, make_cut(_)).WillOnce(Return(other)).WillOnce(Return(sampled));
    ON_CALL(read_cut, read_cut(other_cut)).WillByDefault(Return(make_traced(other_cut, 3, 5, 1)));
    EXPECT_CALL(try_share_helper, try_share_helper(Field(&traced_cut::cut, sampled_cut), _, _, _))
        .WillOnce(Return(true));
    EXPECT_TRUE(sut.try_create_helper(model));
}
