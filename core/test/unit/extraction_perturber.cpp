#include <memory>
#include <string>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/extraction_perturber.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockFindCuts {
    MOCK_METHOD(std::vector<cut>, find_cuts, (expression&));
};
struct MockFindRegion {
    MOCK_METHOD(cut_region, find_region, (const cut&));
};
struct MockFindSignature {
    MOCK_METHOD(function_signature, find_signature, (const cut&, const cut_region&));
};
struct MockAcceptMove {
    MOCK_METHOD(bool, accept_move, (long long));
};
struct MockTryExtractCut {
    MOCK_METHOD(std::shared_ptr<const function_definition>, try_extract_cut, (const cut&, std::string));
};
struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// The model has two cuts, rooted at 1 and 2; the draw picks the second. Its function takes three bits. By default
// the move is accepted and the extraction makes `helper`, named "h0".
struct ExtractionPerturberTest : public ::testing::Test {
    NiceMock<MockFindCuts> find_cuts;
    NiceMock<MockFindRegion> find_region;
    NiceMock<MockFindSignature> find_signature;
    NiceMock<MockAcceptMove> accept_move;
    NiceMock<MockTryExtractCut> try_extract_cut;
    NiceMock<MockMakeName> make_name;
    NiceMock<MockDraw> draw;
    extraction_perturber<NiceMock<MockFindCuts>, NiceMock<MockFindRegion>, NiceMock<MockFindSignature>,
                         NiceMock<MockAcceptMove>, NiceMock<MockTryExtractCut>, NiceMock<MockMakeName>,
                         NiceMock<MockDraw>>
        sut{find_cuts, find_region, find_signature, accept_move, try_extract_cut, make_name, draw};

    expression model{.parameter_count = 3, .roots = {1}, .nodes = {}};
    std::vector<cut> cuts{cut{.expression = &model, .root = 1, .frontier = {}},
                          cut{.expression = &model, .root = 2, .frontier = {5}}};
    cut_region region{.interior = {2, 3}, .edges = {5}, .reads_arguments = true};
    std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(
        function_definition{.name = "h0", .parameter_count = 3, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(find_cuts, find_cuts(_)).WillByDefault(Return(cuts));
        ON_CALL(draw, draw(_)).WillByDefault(Return(1));
        ON_CALL(find_region, find_region(_)).WillByDefault(Return(region));
        ON_CALL(find_signature, find_signature(_, _)).WillByDefault(Return(function_signature{.parameter_count = 3}));
        ON_CALL(accept_move, accept_move(_)).WillByDefault(Return(true));
        ON_CALL(make_name, make_name()).WillByDefault(Return("h0"));
        ON_CALL(try_extract_cut, try_extract_cut(_, _)).WillByDefault(Return(helper));
    }
};

}

TEST_F(ExtractionPerturberTest, AModelWithNoCutIsLeftAlone) {
    EXPECT_CALL(find_cuts, find_cuts(Ref(model))).WillOnce(Return(std::vector<cut>{}));
    EXPECT_CALL(accept_move, accept_move(_)).Times(0);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.perturb_extraction(model));
}

TEST_F(ExtractionPerturberTest, TheDrawnCutsRegionAndSignatureAreFound) {
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_CALL(find_region, find_region(cuts[1])).WillOnce(Return(region));
    EXPECT_CALL(find_signature, find_signature(cuts[1], region))
        .WillOnce(Return(function_signature{.parameter_count = 3}));
    sut.perturb_extraction(model);
}

TEST_F(ExtractionPerturberTest, TheAcceptorIsAskedAboutGrowthByOneCallAndAParamPerInput) {
    EXPECT_CALL(accept_move, accept_move(-4)).WillOnce(Return(true));
    sut.perturb_extraction(model);
}

TEST_F(ExtractionPerturberTest, ACutWithNoInputCostsOnlyTheCall) {
    ON_CALL(find_signature, find_signature(_, _)).WillByDefault(Return(function_signature{.parameter_count = 0}));
    EXPECT_CALL(accept_move, accept_move(-1)).WillOnce(Return(true));
    sut.perturb_extraction(model);
}

TEST_F(ExtractionPerturberTest, AGrowthTheAcceptorRefusesExtractsNothing) {
    ON_CALL(accept_move, accept_move(_)).WillByDefault(Return(false));
    EXPECT_CALL(make_name, make_name()).Times(0);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.perturb_extraction(model));
}

TEST_F(ExtractionPerturberTest, AnAcceptedCutIsExtractedUnderANewNameAndTheModelHasChanged) {
    InSequence order;
    EXPECT_CALL(make_name, make_name()).WillOnce(Return("h7"));
    EXPECT_CALL(try_extract_cut, try_extract_cut(cuts[1], std::string("h7"))).WillOnce(Return(helper));
    EXPECT_TRUE(sut.perturb_extraction(model));
}

TEST_F(ExtractionPerturberTest, AnExtractionThatMakesNoHelperLeavesTheModelUnchanged) {
    ON_CALL(try_extract_cut, try_extract_cut(_, _)).WillByDefault(Return(nullptr));
    EXPECT_FALSE(sut.perturb_extraction(model));
}
