#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/helper_creator.hpp"
#include "value_objects/cut_call.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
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
struct MockFindRegion {
    MOCK_METHOD(cut_region, find_region, (const cut&), (const));
};
struct MockFindSignature {
    MOCK_METHOD(function_signature, find_signature, (const cut&, const cut_region&), (const));
};
struct MockCopyCut {
    MOCK_METHOD(copied_cut, copy_cut, (const cut&, const cut_region&, const function_signature&, std::string),
                (const));
};
struct MockFitCandidate {
    MOCK_METHOD(std::optional<replacement>, fit_candidate, (const traced_cut&, definition_t), (const));
};
struct MockTryExtractCut {
    MOCK_METHOD(definition_t, try_extract_cut, (const cut&, std::string));
};
struct MockReplaceCut {
    MOCK_METHOD(cut_call, replace_cut, (replacement));
};
struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};

using creator_t = helper_creator<NiceMock<MockMakeCut>, NiceMock<MockReadCut>, NiceMock<MockFindRegion>,
                                 NiceMock<MockFindSignature>, NiceMock<MockCopyCut>, NiceMock<MockFitCandidate>,
                                 NiceMock<MockTryExtractCut>, NiceMock<MockReplaceCut>, NiceMock<MockMakeName>>;

// The first cut made is rooted at 1, with interior {1, 2, 3}, the edge 4, two inputs and one row; every later cut made
// is the partner, rooted at 10, with interior {10, 11}, the edge 12 and two inputs. At most four partners are drawn.
// The partner's copy is `copy_helper`, and it fits the first cut; the extraction gives `extracted_helper`, and it fits
// the first cut read again, `reread` (its row took 2 steps, not 1). Names are "name0", "name1", ….
struct HelperCreatorTest : public ::testing::Test {
    NiceMock<MockMakeCut> make_cut;
    NiceMock<MockReadCut> read_cut;
    NiceMock<MockFindRegion> find_region;
    NiceMock<MockFindSignature> find_signature;
    NiceMock<MockCopyCut> copy_cut;
    NiceMock<MockFitCandidate> fit_candidate;
    NiceMock<MockTryExtractCut> try_extract_cut;
    NiceMock<MockReplaceCut> replace_cut;
    NiceMock<MockMakeName> make_name;
    creator_t sut{make_cut,      read_cut,        find_region, find_signature, copy_cut,
                  fit_candidate, try_extract_cut, replace_cut, make_name,      4};

    definition_t copy_helper = make_named("copy");
    definition_t extracted_helper = make_named("extracted");
    expression model{.parameter_count = 1, .roots = {1}, .nodes = {}};
    cut first{.expression = &model, .root = 1, .frontier = {4}};
    cut partner{.expression = &model, .root = 10, .frontier = {12}};
    cut_region partner_region{.interior = {10, 11}, .edges = {12}, .reads_arguments = true};
    function_signature signature{.parameter_count = 2};
    traced_cut traced{.cut = first,
                      .region = cut_region{.interior = {1, 2, 3}, .edges = {4}, .reads_arguments = true},
                      .signature = signature,
                      .rows = {cut_row{.evaluation = nullptr,
                                       .trace_record = nullptr,
                                       .example = example{.inputs = {true, false}, .output = true},
                                       .interior_steps = 1}}};
    traced_cut reread = make_reread();
    size_t cuts_made;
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
    static bool is_reread(const traced_cut& fitted_on) {
        return fitted_on.rows.size() == 1 && fitted_on.rows.front().interior_steps == 2;
    }
    replacement make_replacement(const traced_cut& fitted_on, definition_t candidate) const {
        return replacement{.cut = fitted_on.cut, .region = fitted_on.region, .candidate = candidate, .rows = {}};
    }

    void SetUp() override {
        cuts_made = 0;
        cuts_read = 0;
        names_made = 0;
        ON_CALL(make_cut, make_cut(_)).WillByDefault([this](expression&) -> std::optional<cut> {
            return cuts_made++ == 0 ? first : partner;
        });
        ON_CALL(read_cut, read_cut(_)).WillByDefault([this](const cut&) {
            return cuts_read++ == 0 ? traced : reread;
        });
        ON_CALL(find_region, find_region(_)).WillByDefault(Return(partner_region));
        ON_CALL(find_signature, find_signature(_, _)).WillByDefault(Return(signature));
        ON_CALL(copy_cut, copy_cut(_, _, _, _))
            .WillByDefault(Return(copied_cut{.helper = copy_helper, .copied = {}, .edge_params = {}}));
        ON_CALL(fit_candidate, fit_candidate(_, _))
            .WillByDefault([this](const traced_cut& fitted_on, definition_t candidate) {
                return std::optional<replacement>(make_replacement(fitted_on, candidate));
            });
        EXPECT_CALL(fit_candidate, fit_candidate(_, _)).Times(AnyNumber());
        ON_CALL(try_extract_cut, try_extract_cut(_, _)).WillByDefault(Return(extracted_helper));
        ON_CALL(replace_cut, replace_cut(_)).WillByDefault(Return(cut_call{.call_node = 900, .param_nodes = {}}));
        ON_CALL(make_name, make_name()).WillByDefault([this]() { return "name" + std::to_string(names_made++); });
    }
};

}

TEST_F(HelperCreatorTest, TheDefaultsAreSixteenPartnerDrawsAndCutsOfThreeNodes) {
    EXPECT_EQ(k_core_default_partner_draws, 16u);
    EXPECT_EQ(k_core_min_shared_cut_size, 3u);
}

TEST_F(HelperCreatorTest, AModelWithNoCutIsLeftAlone) {
    EXPECT_CALL(make_cut, make_cut(Ref(model))).WillOnce(Return(std::nullopt));
    EXPECT_CALL(read_cut, read_cut(_)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, TheFirstCutMadeIsReadBeforeAndAfterTheExtraction) {
    EXPECT_CALL(read_cut, read_cut(first)).WillOnce(Return(traced)).WillOnce(Return(reread));
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, AFirstCutSmallerThanThreeNodesIsLeftAloneAndNoPartnerIsDrawn) {
    traced.region.interior = {1, 2};
    EXPECT_CALL(make_cut, make_cut(_)).Times(1);
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, AFirstCutOfThreeNodesIsLargeEnough) {
    EXPECT_CALL(try_extract_cut, try_extract_cut(partner, _)).Times(1);
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, AFirstCutNoEvaluationSeesIsLeftAloneAndNoPartnerIsDrawn) {
    traced.rows.clear();
    EXPECT_CALL(make_cut, make_cut(_)).Times(1);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, PartnersAreDrawnUpToThePartnerDrawsAndNoneFittingLeavesTheModelAlone) {
    ON_CALL(fit_candidate, fit_candidate(_, _)).WillByDefault([](const traced_cut&, definition_t) { return std::optional<replacement>(); });
    EXPECT_CALL(make_cut, make_cut(Ref(model))).Times(5);
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(4);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(0);
    EXPECT_CALL(replace_cut, replace_cut(_)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, APartnerNotMadeCountsAsADraw) {
    EXPECT_CALL(make_cut, make_cut(_))
        .WillOnce(Return(first))
        .WillOnce(Return(std::nullopt))
        .WillOnce(Return(std::nullopt))
        .WillOnce(Return(std::nullopt))
        .WillOnce(Return(std::nullopt));
    EXPECT_CALL(find_region, find_region(_)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, ThePartnersRegionAndSignatureAreFound) {
    EXPECT_CALL(find_region, find_region(partner)).WillOnce(Return(partner_region));
    EXPECT_CALL(find_signature, find_signature(partner, partner_region)).WillOnce(Return(signature));
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, APartnerWithAnotherSignatureIsSkippedUncopied) {
    EXPECT_CALL(find_signature, find_signature(_, _))
        .WillOnce(Return(function_signature{.parameter_count = 3}))
        .WillOnce(Return(signature));
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(1);
    EXPECT_CALL(make_cut, make_cut(_)).Times(3);
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, NoPartnerWithTheSignatureLeavesTheModelAlone) {
    ON_CALL(find_signature, find_signature(_, _)).WillByDefault(Return(function_signature{.parameter_count = 1}));
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, APartnerSharingAnInteriorNodeIsSkippedUncopied) {
    ON_CALL(find_region, find_region(_))
        .WillByDefault(Return(cut_region{.interior = {10, 3}, .edges = {12}, .reads_arguments = true}));
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, APartnerWithTheFirstRootAmongItsEdgesIsSkippedUncopied) {
    ON_CALL(find_region, find_region(_))
        .WillByDefault(Return(cut_region{.interior = {10, 11}, .edges = {12, 1}, .reads_arguments = true}));
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, APartnerRootedAtAnEdgeOfTheFirstIsSkippedUncopied) {
    partner.root = 4;
    ON_CALL(find_region, find_region(_))
        .WillByDefault(Return(cut_region{.interior = {4, 11}, .edges = {12}, .reads_arguments = true}));
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(0);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, AnOverlappingPartnerIsSkippedAndTheNextDrawnIsTried) {
    EXPECT_CALL(find_region, find_region(_))
        .WillOnce(Return(cut_region{.interior = {10, 2}, .edges = {12}, .reads_arguments = true}))
        .WillOnce(Return(partner_region));
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).Times(1);
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, ThePartnerIsCopiedWithItsRegionAndSignatureUnderANewName) {
    EXPECT_CALL(copy_cut, copy_cut(partner, partner_region, signature, std::string("name0")))
        .WillOnce(Return(copied_cut{.helper = copy_helper, .copied = {}, .edge_params = {}}));
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, TheCopyIsFittedOnTheFirstTracedCut) {
    EXPECT_CALL(fit_candidate, fit_candidate(_, copy_helper))
        .WillOnce([this](const traced_cut& fitted_on, definition_t) {
            EXPECT_EQ(fitted_on.cut, first);
            EXPECT_FALSE(is_reread(fitted_on));
            return std::optional<replacement>(make_replacement(fitted_on, copy_helper));
        });
    sut.try_create_helper(model);
}

TEST_F(HelperCreatorTest, ACopyThatDoesNotFitIsDroppedAndTheNextPartnerIsTried) {
    EXPECT_CALL(fit_candidate, fit_candidate(_, copy_helper))
        .WillOnce([](const traced_cut&, definition_t) { return std::optional<replacement>(); })
        .WillOnce([this](const traced_cut& fitted_on, definition_t candidate) {
            return std::optional<replacement>(make_replacement(fitted_on, candidate));
        });
    EXPECT_CALL(make_cut, make_cut(_)).Times(3);
    EXPECT_CALL(try_extract_cut, try_extract_cut(partner, _)).Times(1);
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, AFittingCopyExtractsThePartnerThenRereadsAndFitsTheFirstCutThenReplacesIt) {
    InSequence order;
    EXPECT_CALL(read_cut, read_cut(first)).WillOnce(Return(traced));
    EXPECT_CALL(copy_cut, copy_cut(partner, _, _, _))
        .WillOnce(Return(copied_cut{.helper = copy_helper, .copied = {}, .edge_params = {}}));
    EXPECT_CALL(fit_candidate, fit_candidate(_, copy_helper))
        .WillOnce([this](const traced_cut& fitted_on, definition_t candidate) {
            return std::optional<replacement>(make_replacement(fitted_on, candidate));
        });
    EXPECT_CALL(try_extract_cut, try_extract_cut(partner, std::string("name1"))).WillOnce(Return(extracted_helper));
    EXPECT_CALL(read_cut, read_cut(first)).WillOnce(Return(reread));
    EXPECT_CALL(fit_candidate, fit_candidate(_, extracted_helper))
        .WillOnce([this](const traced_cut& fitted_on, definition_t candidate) {
            EXPECT_TRUE(is_reread(fitted_on));
            return std::optional<replacement>(make_replacement(fitted_on, candidate));
        });
    EXPECT_CALL(replace_cut, replace_cut(_)).WillOnce([this](replacement written) {
        EXPECT_EQ(written.cut, first);
        EXPECT_EQ(written.candidate, extracted_helper);
        return cut_call{.call_node = 900, .param_nodes = {}};
    });
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, OnlyOnePartnerIsExtracted) {
    EXPECT_CALL(make_cut, make_cut(_)).Times(2);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(1);
    EXPECT_CALL(replace_cut, replace_cut(_)).Times(1);
    EXPECT_TRUE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, AFailedExtractionLeavesTheModelUnchangedAndReplacesNothing) {
    ON_CALL(try_extract_cut, try_extract_cut(_, _)).WillByDefault(Return(nullptr));
    EXPECT_CALL(read_cut, read_cut(_)).Times(1);
    EXPECT_CALL(replace_cut, replace_cut(_)).Times(0);
    EXPECT_CALL(make_cut, make_cut(_)).Times(2);
    EXPECT_FALSE(sut.try_create_helper(model));
}

TEST_F(HelperCreatorTest, AFirstCutRefusedAfterTheExtractionStillChangesTheModelButIsNotReplaced) {
    ON_CALL(fit_candidate, fit_candidate(_, extracted_helper)).WillByDefault([](const traced_cut&, definition_t) { return std::optional<replacement>(); });
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(1);
    EXPECT_CALL(replace_cut, replace_cut(_)).Times(0);
    EXPECT_TRUE(sut.try_create_helper(model));
}
