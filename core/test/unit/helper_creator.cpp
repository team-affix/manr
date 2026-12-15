#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/helper_creator.hpp"
#include "value_objects/expression.hpp"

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
struct MockCopyCut {
    MOCK_METHOD(copied_cut, copy_cut, (const cut&, const cut_region&, const function_signature&, std::string),
                (const));
};
struct MockFindFingerprint {
    MOCK_METHOD(std::optional<fingerprint>, find_fingerprint, (const function_definition&), (const));
};
struct MockFindPartner {
    MOCK_METHOD(std::optional<partner>, find_partner, (const traced_cut&, const fingerprint&));
};
struct MockIndexCut {
    MOCK_METHOD(void, index_cut, (const fingerprint&, const cut&));
};
struct MockTryExtractCut {
    MOCK_METHOD(definition_t, try_extract_cut, (const cut&, std::string));
};
struct MockMakeWiredCall {
    MOCK_METHOD(definition_t, make_wired_call, (definition_t, const std::vector<size_t>&, size_t));
};
struct MockTryWriteCandidate {
    MOCK_METHOD(bool, try_write_candidate, (const traced_cut&, definition_t));
};
struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};

using creator_t = helper_creator<NiceMock<MockMakeCut>, NiceMock<MockReadCut>, NiceMock<MockCopyCut>,
                                 NiceMock<MockFindFingerprint>, NiceMock<MockFindPartner>, NiceMock<MockIndexCut>,
                                 NiceMock<MockTryExtractCut>, NiceMock<MockMakeWiredCall>,
                                 NiceMock<MockTryWriteCandidate>, NiceMock<MockMakeName>>;

// The cut made is `first`, rooted at 1, with interior {1, 2, 3}, the edge 4, two inputs and one row; read again after
// the extraction it is `reread` (its row took 2 steps, not 1). Its copy is `copy_helper`, whose fingerprint is
// `print`. The partner found is rooted at 10, wired crossed; its extraction gives `extracted_helper`, and the wired
// call made of it is `wired`, which is written. Names are "name0", "name1", ….
struct HelperCreatorTest : public ::testing::Test {
    NiceMock<MockMakeCut> make_cut;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockCopyCut> copy_cut;
    NiceMock<MockFindFingerprint> find_fingerprint;
    NiceMock<MockFindPartner> find_partner;
    NiceMock<MockIndexCut> index_cut;
    NiceMock<MockTryExtractCut> try_extract_cut;
    NiceMock<MockMakeWiredCall> make_wired_call;
    NiceMock<MockTryWriteCandidate> try_write_candidate;
    NiceMock<MockMakeName> make_name;
    creator_t sut{make_cut,  read_cut,        copy_cut,        find_fingerprint,    find_partner,
                  index_cut, try_extract_cut, make_wired_call, try_write_candidate, make_name};

    definition_t copy_helper = make_named("copy");
    definition_t extracted_helper = make_named("extracted");
    definition_t wired = make_named("wired");
    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};
    cut first{.expression = &model, .root = 1, .frontier = {4}};
    function_signature signature{.parameter_count = 2};
    traced_cut traced{.cut = first,
                      .region = cut_region{.interior = {1, 2, 3}, .edges = {4}, .reads_arguments = true},
                      .signature = signature,
                      .rows = {cut_row{.evaluation = nullptr,
                                       .trace_record = nullptr,
                                       .example = example{.inputs = {true, false}, .output = true},
                                       .interior_steps = 1}}};
    traced_cut reread = make_reread();
    fingerprint print{.table = {false, false, true, false}, .order = {0, 1}};
    partner found{.cut = cut{.expression = &model, .root = 10, .frontier = {12}}, .wiring = {1, 0}};
    size_t cuts_read;
    size_t names_made;

    static definition_t make_named(const char* name) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .parameter_count = 2, .callable = {}, .expression = nullptr});
    }
    traced_cut make_reread() const {
        traced_cut again = traced;
        again.rows.front().interior_steps = 2;
        return again;
    }
    static bool is_reread(const traced_cut& written_on) {
        return written_on.rows.size() == 1 && written_on.rows.front().interior_steps == 2;
    }

    void SetUp() override {
        cuts_read = 0;
        names_made = 0;
        ON_CALL(make_cut, make_cut(_)).WillByDefault(Return(first));
        ON_CALL(read_cut, read_cut(_)).WillByDefault([this](const cut&) {
            return cuts_read++ == 0 ? traced : reread;
        });
        ON_CALL(copy_cut, copy_cut(_, _, _, _))
            .WillByDefault(Return(copied_cut{.helper = copy_helper, .copied = {}, .edge_params = {}}));
        ON_CALL(find_fingerprint, find_fingerprint(_)).WillByDefault(Return(print));
        ON_CALL(find_partner, find_partner(_, _)).WillByDefault(Return(found));
        ON_CALL(try_extract_cut, try_extract_cut(_, _)).WillByDefault(Return(extracted_helper));
        ON_CALL(make_wired_call, make_wired_call(_, _, _)).WillByDefault(Return(wired));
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
    EXPECT_CALL(index_cut, index_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, OneCutIsMadeFromTheModelAndRead) {
    EXPECT_CALL(make_cut, make_cut(Ref(model))).WillOnce(Return(first));
    EXPECT_CALL(read_cut, read_cut(first)).WillOnce(Return(traced)).WillOnce(Return(reread));
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, ACutSmallerThanThreeNodesIsLeftAloneUncopiedAndUnindexed) {
    traced.region.interior = {1, 2};
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_CALL(find_partner, find_partner(_, _)).Times(0);
    EXPECT_CALL(index_cut, index_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, ACutOfThreeNodesIsLargeEnough) {
    EXPECT_CALL(try_extract_cut, try_extract_cut(found.cut, _)).Times(1);
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, ACutNoEvaluationSeesIsLeftAloneUncopiedAndUnindexed) {
    traced.rows.clear();
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_CALL(index_cut, index_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, TheCutIsCopiedWithItsRegionAndSignatureUnderANewName) {
    EXPECT_CALL(copy_cut, copy_cut(first, traced.region, signature, std::string("name0")))
        .WillOnce(Return(copied_cut{.helper = copy_helper, .copied = {}, .edge_params = {}}));
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, TheFingerprintIsFoundFromTheCopy) {
    EXPECT_CALL(find_fingerprint, find_fingerprint(Ref(*copy_helper))).WillOnce(Return(print));
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, ACutWithNoFingerprintIsLeftAloneUnindexedAndNoPartnerIsSought) {
    ON_CALL(find_fingerprint, find_fingerprint(_)).WillByDefault(Return(std::nullopt));
    EXPECT_CALL(find_partner, find_partner(_, _)).Times(0);
    EXPECT_CALL(index_cut, index_cut(_, _)).Times(0);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, APartnerIsSoughtForTheTracedCutUnderItsFingerprint) {
    EXPECT_CALL(find_partner, find_partner(_, print)).WillOnce([this](const traced_cut& sought, const fingerprint&) {
        EXPECT_EQ(sought.cut, first);
        EXPECT_FALSE(is_reread(sought));
        return std::optional<partner>(found);
    });
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, ACutWithNoPartnerIsIndexedUnderItsFingerprintAndTheModelIsLeftAlone) {
    ON_CALL(find_partner, find_partner(_, _)).WillByDefault(Return(std::nullopt));
    EXPECT_CALL(index_cut, index_cut(print, first)).Times(1);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, ACutWithAPartnerIsNotIndexed) {
    EXPECT_CALL(index_cut, index_cut(_, _)).Times(0);
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, ThePartnerIsExtractedThenAWiredCallIsWrittenOverTheRereadCut) {
    InSequence order;
    EXPECT_CALL(read_cut, read_cut(first)).WillOnce(Return(traced));
    EXPECT_CALL(find_partner, find_partner(_, print)).WillOnce(Return(found));
    EXPECT_CALL(try_extract_cut, try_extract_cut(found.cut, std::string("name1"))).WillOnce(Return(extracted_helper));
    EXPECT_CALL(make_wired_call, make_wired_call(extracted_helper, found.wiring, 2u)).WillOnce(Return(wired));
    EXPECT_CALL(read_cut, read_cut(first)).WillOnce(Return(reread));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, wired))
        .WillOnce([this](const traced_cut& written_on, definition_t) {
            EXPECT_EQ(written_on.cut, first);
            EXPECT_TRUE(is_reread(written_on));
            return true;
        });
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, TheWiredCallTakesAsManyInputsAsTheCut) {
    traced.signature.parameter_count = 3;
    EXPECT_CALL(make_wired_call, make_wired_call(_, _, 3u)).WillOnce(Return(wired));
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, AFailedExtractionLeavesTheModelUnchangedWritesNothingAndIndexesNothing) {
    ON_CALL(try_extract_cut, try_extract_cut(_, _)).WillByDefault(Return(nullptr));
    EXPECT_CALL(make_wired_call, make_wired_call(_, _, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(0);
    EXPECT_CALL(index_cut, index_cut(_, _)).Times(0);
    EXPECT_CALL(read_cut, read_cut(_)).Times(1);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, ACutRefusedAfterTheExtractionStillChangesTheModel) {
    ON_CALL(try_write_candidate, try_write_candidate(_, _)).WillByDefault(Return(false));
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(1);
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, OnlyOneCutIsMadeAndOnePartnerExtracted) {
    EXPECT_CALL(make_cut, make_cut(_)).Times(1);
    EXPECT_CALL(find_partner, find_partner(_, _)).Times(1);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(1);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _)).Times(1);
    EXPECT_TRUE(sut.try_create_helper(model));
}
