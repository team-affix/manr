#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/helper_creator.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using definition_t = std::shared_ptr<const function_definition>;
using wiring_t = std::vector<size_t>;

struct MockMakeCut {
    MOCK_METHOD(std::optional<cut>, make_cut, (expression&));
};
struct MockReadCut {
    MOCK_METHOD(traced_cut, read_cut, (const cut&));
};
struct MockFindPartner {
    MOCK_METHOD(std::optional<wired_cut>, find_partner, (const traced_cut&));
};
struct MockIndexCut {
    MOCK_METHOD(void, index_cut, (size_t, const cut&));
};
struct MockTryExtractCut {
    MOCK_METHOD(definition_t, try_extract_cut, (const cut&, std::string));
};
struct MockMakeWiredCall {
    MOCK_METHOD(definition_t, make_wired_call, (definition_t, const wiring_t&, size_t));
};
struct MockTryWriteCandidate {
    MOCK_METHOD(bool, try_write_candidate, (const traced_cut&, definition_t));
};
struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};

using creator_t = helper_creator<NiceMock<MockMakeCut>, NiceMock<MockReadCut>, NiceMock<MockFindPartner>,
                                 NiceMock<MockIndexCut>, NiceMock<MockTryExtractCut>, NiceMock<MockMakeWiredCall>,
                                 NiceMock<MockTryWriteCandidate>, NiceMock<MockMakeName>>;

// The cut drawn is `drawn`, rooted at 1, with interior {1, 2, 3}, the edge 4, two inputs and one row; read again after
// the extraction it is `reread` (its row took 2 steps, not 1). The partner found is `found`, rooted at 10 and wired
// with its inputs swapped; its extraction gives `extracted_helper`, and the call of it so wired is `wired_call`, which
// is written. Names are "name0", "name1", ….
struct HelperCreatorTest : public ::testing::Test {
    NiceMock<MockMakeCut> make_cut;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockFindPartner> find_partner;
    NiceMock<MockIndexCut> index_cut;
    NiceMock<MockTryExtractCut> try_extract_cut;
    NiceMock<MockMakeWiredCall> make_wired_call;
    NiceMock<MockTryWriteCandidate> try_write_candidate;
    NiceMock<MockMakeName> make_name;
    creator_t sut{make_cut,        read_cut,          find_partner,        index_cut,
                  try_extract_cut, make_wired_call,   try_write_candidate, make_name};

    definition_t extracted_helper = std::make_shared<const function_definition>(
        function_definition{.name = "extracted", .parameter_count = 2, .callable = {}, .expression = nullptr});
    definition_t wired_call = std::make_shared<const function_definition>(
        function_definition{.name = "wired", .parameter_count = 2, .callable = {}, .expression = nullptr});
    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};
    cut drawn{.expression = &model, .root = 1, .frontier = {4}};
    function_signature signature{.parameter_count = 2};
    example_columns seen{
        .inputs = columns{.row_count = 2, .bits = {bit_column::pack({true, false}), bit_column::pack({false, true})}},
        .output = bit_column::pack({true, false})};
    traced_cut traced{.cut = drawn,
                      .region = cut_region{.interior = {1, 2, 3}, .edges = {4}, .reads_arguments = true},
                      .signature = signature,
                      .rows = {cut_row{.evaluation = nullptr,
                                       .trace_record = nullptr,
                                       .seen = seen,
                                       .interior_steps = 1}}};
    traced_cut reread = make_reread();
    cut partner{.expression = &model, .root = 10, .frontier = {12}};
    wired_cut found{.cut = partner, .wiring = {1, 0}};
    size_t cuts_read;
    size_t names_made;

    traced_cut make_reread() const {
        traced_cut again = traced;
        again.rows.front().interior_steps = 2;
        return again;
    }
    static bool is_reread(const traced_cut& read) {
        return read.rows.size() == 1 && read.rows.front().interior_steps == 2;
    }

    void SetUp() override {
        cuts_read = 0;
        names_made = 0;
        ON_CALL(make_cut, make_cut(_)).WillByDefault(Return(drawn));
        ON_CALL(read_cut, read_cut(_)).WillByDefault([this](const cut&) {
            return cuts_read++ == 0 ? traced : reread;
        });
        ON_CALL(find_partner, find_partner(_)).WillByDefault(Return(found));
        ON_CALL(try_extract_cut, try_extract_cut(_, _)).WillByDefault(Return(extracted_helper));
        ON_CALL(make_wired_call, make_wired_call(_, _, _)).WillByDefault(Return(wired_call));
        ON_CALL(try_write_candidate, try_write_candidate(_, _)).WillByDefault(Return(true));
        ON_CALL(make_name, make_name()).WillByDefault([this]() { return "name" + std::to_string(names_made++); });
    }
};

}

TEST_F(HelperCreatorTest, TheFewestNodesOfASharedCutIsThree) {
    EXPECT_EQ(k_core_min_shared_cut_size, 3u);
}

TEST_F(HelperCreatorTest, AModelWithNoCutIsLeftAlone) {
    EXPECT_CALL(make_cut, make_cut(Ref(model))).WillOnce(Return(std::nullopt));
    EXPECT_CALL(read_cut, read_cut(_)).Times(0);
    EXPECT_CALL(find_partner, find_partner(_)).Times(0);
    EXPECT_CALL(index_cut, index_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, OneCutIsDrawnFromTheModelAndRead) {
    EXPECT_CALL(make_cut, make_cut(Ref(model))).WillOnce(Return(drawn));
    EXPECT_CALL(read_cut, read_cut(drawn)).WillOnce(Return(traced)).WillOnce(Return(reread));
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, ACutSmallerThanThreeNodesIsLeftAloneUnsoughtAndUnindexed) {
    traced.region.interior = {1, 2};
    EXPECT_CALL(find_partner, find_partner(_)).Times(0);
    EXPECT_CALL(index_cut, index_cut(_, _)).Times(0);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, ACutOfThreeNodesIsLargeEnough) {
    EXPECT_CALL(try_extract_cut, try_extract_cut(partner, _)).Times(1);
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, ACutNoEvaluationSeesIsLeftAloneUnsoughtAndUnindexed) {
    traced.rows.clear();
    EXPECT_CALL(find_partner, find_partner(_)).Times(0);
    EXPECT_CALL(index_cut, index_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, APartnerIsSoughtForTheCutAsFirstRead) {
    EXPECT_CALL(find_partner, find_partner(_)).WillOnce([this](const traced_cut& sought) {
        EXPECT_EQ(sought.cut, drawn);
        EXPECT_EQ(sought.region, traced.region);
        EXPECT_FALSE(is_reread(sought));
        return std::optional<wired_cut>(found);
    });
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, ACutWithNoPartnerIsIndexedUnderItsInputCountAndTheModelIsLeftAlone) {
    ON_CALL(find_partner, find_partner(_)).WillByDefault(Return(std::nullopt));
    EXPECT_CALL(index_cut, index_cut(2u, drawn)).Times(1);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(0);
    EXPECT_CALL(make_wired_call, make_wired_call(_, _, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(0);
    EXPECT_CALL(read_cut, read_cut(_)).Times(1);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, ACutIsIndexedUnderAsManyInputsAsItTakes) {
    traced.signature.parameter_count = 3;
    ON_CALL(find_partner, find_partner(_)).WillByDefault(Return(std::nullopt));
    EXPECT_CALL(index_cut, index_cut(3u, drawn)).Times(1);
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, ACutWithAPartnerIsNotIndexed) {
    EXPECT_CALL(index_cut, index_cut(_, _)).Times(0);
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, ThePartnerIsExtractedThenItsWiredCallIsWrittenOverTheRereadCut) {
    InSequence order;
    EXPECT_CALL(read_cut, read_cut(drawn)).WillOnce(Return(traced));
    EXPECT_CALL(find_partner, find_partner(_)).WillOnce(Return(found));
    EXPECT_CALL(try_extract_cut, try_extract_cut(partner, std::string("name0"))).WillOnce(Return(extracted_helper));
    EXPECT_CALL(make_wired_call, make_wired_call(extracted_helper, (wiring_t{1, 0}), 2u))
        .WillOnce(Return(wired_call));
    EXPECT_CALL(read_cut, read_cut(drawn)).WillOnce(Return(reread));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, wired_call))
        .WillOnce([this](const traced_cut& written_on, definition_t) {
            EXPECT_EQ(written_on.cut, drawn);
            EXPECT_TRUE(is_reread(written_on));
            return true;
        });
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, TheCallIsWiredAsThePartnerWasFoundOverAsManyInputsAsTheDrawnCutTakes) {
    traced.signature.parameter_count = 3;
    ON_CALL(find_partner, find_partner(_))
        .WillByDefault(Return(wired_cut{.cut = partner, .wiring = {2, 0, 1}}));
    EXPECT_CALL(make_wired_call, make_wired_call(extracted_helper, (wiring_t{2, 0, 1}), 3u))
        .WillOnce(Return(wired_call));
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, AFailedExtractionLeavesTheModelUnchangedWritesNothingAndIndexesNothing) {
    ON_CALL(try_extract_cut, try_extract_cut(_, _)).WillByDefault(Return(nullptr));
    EXPECT_CALL(make_wired_call, make_wired_call(_, _, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(0);
    EXPECT_CALL(index_cut, index_cut(_, _)).Times(0);
    EXPECT_CALL(read_cut, read_cut(_)).Times(1);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, AWiredCallTheWriteRefusesStillLeavesTheModelChanged) {
    ON_CALL(try_write_candidate, try_write_candidate(_, _)).WillByDefault(Return(false));
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(1);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(1);
    EXPECT_CALL(index_cut, index_cut(_, _)).Times(0);
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, OnlyOneCutIsDrawnOnePartnerExtractedAndOneWiredCallWritten) {
    EXPECT_CALL(make_cut, make_cut(_)).Times(1);
    EXPECT_CALL(find_partner, find_partner(_)).Times(1);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(1);
    EXPECT_CALL(make_wired_call, make_wired_call(_, _, _)).Times(1);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(1);
    EXPECT_CALL(make_name, make_name()).Times(1);
    EXPECT_TRUE(sut.try_create_helper(model));
}
