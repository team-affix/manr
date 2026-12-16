#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/helper_creator.hpp"
#include "value_objects/cut_call.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/replacement_row.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using definition_t = std::shared_ptr<const function_definition>;

struct MockMakeCut {
    MOCK_METHOD(std::optional<cut>, make_cut, (expression&));
};
struct MockReadCut {
    MOCK_METHOD(traced_cut, read_cut, (const cut&));
};
struct MockFindPartner {
    MOCK_METHOD(std::optional<cut>, find_partner, (const traced_cut&));
};
struct MockIndexCut {
    MOCK_METHOD(void, index_cut, (size_t, const cut&));
};
struct MockTryExtractCut {
    MOCK_METHOD(definition_t, try_extract_cut, (const cut&, std::string));
};
struct MockFitCandidate {
    MOCK_METHOD(std::optional<replacement>, fit_candidate, (const traced_cut&, definition_t));
};
struct MockReplaceCut {
    MOCK_METHOD(cut_call, replace_cut, (replacement));
};
struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};

using creator_t = helper_creator<NiceMock<MockMakeCut>, NiceMock<MockReadCut>, NiceMock<MockFindPartner>,
                                 NiceMock<MockIndexCut>, NiceMock<MockTryExtractCut>, NiceMock<MockFitCandidate>,
                                 NiceMock<MockReplaceCut>, NiceMock<MockMakeName>>;

// The cut drawn is `drawn`, rooted at 1, with interior {1, 2, 3}, the edge 4, two inputs and one row; read again after
// the extraction it is `reread` (its row took 2 steps, not 1). The partner found is rooted at 10; its extraction gives
// `extracted_helper`, which fits the reread cut as a replacement of `drawn` by it. Names are "name0", "name1", ….
struct HelperCreatorTest : public ::testing::Test {
    NiceMock<MockMakeCut> make_cut;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockFindPartner> find_partner;
    NiceMock<MockIndexCut> index_cut;
    NiceMock<MockTryExtractCut> try_extract_cut;
    NiceMock<MockFitCandidate> fit_candidate;
    NiceMock<MockReplaceCut> replace_cut;
    NiceMock<MockMakeName> make_name;
    creator_t sut{make_cut, read_cut, find_partner, index_cut, try_extract_cut, fit_candidate, replace_cut, make_name};

    definition_t extracted_helper = std::make_shared<const function_definition>(
        function_definition{.name = "extracted", .parameter_count = 2, .callable = {}, .expression = nullptr});
    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};
    cut drawn{.expression = &model, .root = 1, .frontier = {4}};
    function_signature signature{.parameter_count = 2};
    traced_cut traced{.cut = drawn,
                      .region = cut_region{.interior = {1, 2, 3}, .edges = {4}, .reads_arguments = true},
                      .signature = signature,
                      .rows = {cut_row{.evaluation = nullptr,
                                       .trace_record = nullptr,
                                       .example = example{.inputs = {true, false}, .output = true},
                                       .interior_steps = 1}}};
    traced_cut reread = make_reread();
    cut found{.expression = &model, .root = 10, .frontier = {12}};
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
    std::optional<replacement> make_fitted() const {
        return replacement{.cut = drawn, .region = traced.region, .candidate = extracted_helper, .rows = {}};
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
        ON_CALL(fit_candidate, fit_candidate(_, _)).WillByDefault([this](const traced_cut&, definition_t) {
            return make_fitted();
        });
        ON_CALL(replace_cut, replace_cut(_)).WillByDefault([](const replacement&) {
            return cut_call{.call_node = 50, .param_nodes = {}};
        });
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
    EXPECT_CALL(try_extract_cut, try_extract_cut(found, _)).Times(1);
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
        return std::optional<cut>(found);
    });
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, ACutWithNoPartnerIsIndexedUnderItsInputCountAndTheModelIsLeftAlone) {
    ON_CALL(find_partner, find_partner(_)).WillByDefault(Return(std::nullopt));
    EXPECT_CALL(index_cut, index_cut(2u, drawn)).Times(1);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(0);
    EXPECT_CALL(fit_candidate, fit_candidate(_, _)).Times(0);
    EXPECT_CALL(replace_cut, replace_cut(_)).Times(0);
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

TEST_F(HelperCreatorTest, ThePartnerIsExtractedThenTheHelperFitsTheRereadCutAndReplacesIt) {
    InSequence order;
    EXPECT_CALL(read_cut, read_cut(drawn)).WillOnce(Return(traced));
    EXPECT_CALL(find_partner, find_partner(_)).WillOnce(Return(found));
    EXPECT_CALL(try_extract_cut, try_extract_cut(found, std::string("name0"))).WillOnce(Return(extracted_helper));
    EXPECT_CALL(read_cut, read_cut(drawn)).WillOnce(Return(reread));
    EXPECT_CALL(fit_candidate, fit_candidate(_, extracted_helper))
        .WillOnce([this](const traced_cut& fitted_on, definition_t) {
            EXPECT_EQ(fitted_on.cut, drawn);
            EXPECT_TRUE(is_reread(fitted_on));
            return make_fitted();
        });
    EXPECT_CALL(replace_cut, replace_cut(_)).WillOnce([this](const replacement& written) {
        EXPECT_EQ(written.cut, drawn);
        EXPECT_EQ(written.candidate, extracted_helper);
        return cut_call{.call_node = 50, .param_nodes = {}};
    });
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, AFailedExtractionLeavesTheModelUnchangedFitsNothingAndIndexesNothing) {
    ON_CALL(try_extract_cut, try_extract_cut(_, _)).WillByDefault(Return(nullptr));
    EXPECT_CALL(fit_candidate, fit_candidate(_, _)).Times(0);
    EXPECT_CALL(replace_cut, replace_cut(_)).Times(0);
    EXPECT_CALL(index_cut, index_cut(_, _)).Times(0);
    EXPECT_CALL(read_cut, read_cut(_)).Times(1);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, AHelperThatDoesNotFitTheDrawnCutReplacesNothingButTheModelChanged) {
    ON_CALL(fit_candidate, fit_candidate(_, _)).WillByDefault([](const traced_cut&, definition_t) {
        return std::optional<replacement>();
    });
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(1);
    EXPECT_CALL(replace_cut, replace_cut(_)).Times(0);
    EXPECT_CALL(index_cut, index_cut(_, _)).Times(0);
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, OnlyOneCutIsDrawnOnePartnerExtractedAndOneReplacementWritten) {
    EXPECT_CALL(make_cut, make_cut(_)).Times(1);
    EXPECT_CALL(find_partner, find_partner(_)).Times(1);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(1);
    EXPECT_CALL(fit_candidate, fit_candidate(_, _)).Times(1);
    EXPECT_CALL(replace_cut, replace_cut(_)).Times(1);
    EXPECT_CALL(make_name, make_name()).Times(1);
    EXPECT_TRUE(sut.try_create_helper(model));
}
