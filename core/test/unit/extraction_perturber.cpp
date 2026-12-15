#include <memory>
#include <optional>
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

struct MockMakeCut {
    MOCK_METHOD(std::optional<cut>, make_cut, (expression&));
};
struct MockTryExtractCut {
    MOCK_METHOD(std::shared_ptr<const function_definition>, try_extract_cut, (const cut&, std::string));
};
struct MockMakeName {
    MOCK_METHOD(std::string, make_name, ());
};

// The cut made is rooted at 2 and severs 5. By default the extraction makes `helper`, named "h0".
struct ExtractionPerturberTest : public ::testing::Test {
    NiceMock<MockMakeCut> make_cut;
    NiceMock<MockTryExtractCut> try_extract_cut;
    NiceMock<MockMakeName> make_name;
    extraction_perturber<NiceMock<MockMakeCut>, NiceMock<MockTryExtractCut>, NiceMock<MockMakeName>> sut{
        make_cut, try_extract_cut, make_name};

    expression model{.parameter_count = 3, .roots = {1}, .nodes = {}};
    cut made{.expression = &model, .root = 2, .frontier = {5}};
    std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(
        function_definition{.name = "h0", .parameter_count = 3, .callable = {}, .expression = nullptr});

    void SetUp() override {
        ON_CALL(make_cut, make_cut(_)).WillByDefault(Return(made));
        ON_CALL(make_name, make_name()).WillByDefault(Return("h0"));
        ON_CALL(try_extract_cut, try_extract_cut(_, _)).WillByDefault(Return(helper));
    }
};

}

TEST_F(ExtractionPerturberTest, AModelWithNoCutIsLeftAloneAndNothingElseIsAsked) {
    EXPECT_CALL(make_cut, make_cut(Ref(model))).WillOnce(Return(std::nullopt));
    EXPECT_CALL(make_name, make_name()).Times(0);
    EXPECT_CALL(try_extract_cut, try_extract_cut(_, _)).Times(0);
    EXPECT_FALSE(sut.perturb_extraction(model));
}

TEST_F(ExtractionPerturberTest, TheMadeCutIsExtractedUnderANewNameAndTheModelHasChanged) {
    InSequence order;
    EXPECT_CALL(make_cut, make_cut(Ref(model))).WillOnce(Return(made));
    EXPECT_CALL(make_name, make_name()).WillOnce(Return("h7"));
    EXPECT_CALL(try_extract_cut, try_extract_cut(made, std::string("h7"))).WillOnce(Return(helper));
    EXPECT_TRUE(sut.perturb_extraction(model));
}

TEST_F(ExtractionPerturberTest, AnExtractionThatMakesNoHelperLeavesTheModelUnchanged) {
    ON_CALL(try_extract_cut, try_extract_cut(_, _)).WillByDefault(Return(nullptr));
    EXPECT_FALSE(sut.perturb_extraction(model));
}
