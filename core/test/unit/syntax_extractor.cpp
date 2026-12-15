#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/syntax_extractor.hpp"
#include "value_objects/expression.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

struct MockCopyCut {
    MOCK_METHOD(copied_cut, copy_cut, (const cut&, const cut_region&, const function_signature&, std::string),
                (const));
};
struct MockReplaceSyntax {
    MOCK_METHOD(cut_call, replace_syntax, (const cut&, const cut_region&, std::shared_ptr<const function_definition>));
};

// The cut is rooted at 5 of the source, down to the edges 3 and 4. The copier gives `copy`: the helper, the root
// copied to 102 and the edges' params 100 and 101. The replacer gives `call`.
struct SyntaxExtractorTest : public ::testing::Test {
    NiceMock<MockCopyCut> copy_cut;
    NiceMock<MockReplaceSyntax> replace_syntax;
    syntax_extractor<NiceMock<MockCopyCut>, NiceMock<MockReplaceSyntax>> sut{copy_cut, replace_syntax};

    std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(
        function_definition{.name = "helper", .parameter_count = 2, .callable = {}, .expression = nullptr});
    expression source{.parameter_count = 2, .roots = {5}, .nodes = {}};
    cut extracted{.expression = &source, .root = 5, .frontier = {3, 4}};
    cut_region region{.interior = {5}, .edges = {3, 4}, .reads_arguments = false};
    function_signature signature{.parameter_count = 2};
    copied_cut copy{.helper = helper, .copied = {{5, 102}}, .edge_params = {100, 101}};
    cut_call call{.call_node = 900, .param_nodes = {}};

    void SetUp() override {
        ON_CALL(copy_cut, copy_cut(_, _, _, _)).WillByDefault(Return(copy));
        ON_CALL(replace_syntax, replace_syntax(_, _, _)).WillByDefault(Return(call));
    }
};

}

TEST_F(SyntaxExtractorTest, TheCutIsCopiedUnderTheNameWithItsRegionAndSignature) {
    EXPECT_CALL(copy_cut, copy_cut(extracted, region, signature, std::string("named"))).WillOnce(Return(copy));
    sut.extract_syntax(extracted, region, signature, "named");
}

TEST_F(SyntaxExtractorTest, ACallToTheCopiedHelperReplacesTheCut) {
    EXPECT_CALL(replace_syntax, replace_syntax(extracted, region, helper)).WillOnce(Return(call));
    sut.extract_syntax(extracted, region, signature, "helper");
}

TEST_F(SyntaxExtractorTest, TheCutIsCopiedBeforeItsSyntaxIsReplaced) {
    InSequence order;
    EXPECT_CALL(copy_cut, copy_cut(_, _, _, _)).WillOnce(Return(copy));
    EXPECT_CALL(replace_syntax, replace_syntax(_, _, helper)).WillOnce(Return(call));
    sut.extract_syntax(extracted, region, signature, "helper");
}

TEST_F(SyntaxExtractorTest, TheExtractionHoldsTheCopyAndTheCall) {
    const extracted_cut made = sut.extract_syntax(extracted, region, signature, "helper");
    EXPECT_EQ(made, (extracted_cut{.helper = helper, .call = call, .copied = {{5, 102}}, .edge_params = {100, 101}}));
}
