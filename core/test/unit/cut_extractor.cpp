#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_extractor.hpp"
#include "infrastructure/invocation_registry.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;
using owned_t = std::unique_ptr<invocation, invocation_releaser>;

struct MockFindRegion {
    MOCK_METHOD(cut_region, find_region, (const cut&));
};
struct MockFindSignature {
    MOCK_METHOD(function_signature, find_signature, (const cut&, const cut_region&));
};
struct MockGetBodyInvocations {
    MOCK_METHOD(const std::vector<invocation*>&, get_body_invocations, (const body*));
};
struct MockFindRoot {
    MOCK_METHOD(invocation*, find_root, (invocation&));
};
struct MockGetSlack {
    MOCK_METHOD(size_t, get_slack, (const invocation*));
};
struct MockExtractSyntax {
    MOCK_METHOD(extracted_cut, extract_syntax,
                (const cut&, const cut_region&, const function_signature&, std::string));
};
struct MockExtractRecords {
    MOCK_METHOD(invocation*, extract_records, (invocation&, const cut&, const cut_region&, const extracted_cut&));
};
struct MockPropagateSteps {
    MOCK_METHOD(void, propagate_steps, (invocation&, size_t, size_t));
};

// The registry only builds inputs: three rows of the cut's body, two under the first data row and one under the
// second, and for each the helper's invocation the records extractor will say it made.
struct CutExtractorTest : public ::testing::Test {
    invocation_registry registry;
    NiceMock<MockFindRegion> find_region;
    NiceMock<MockFindSignature> find_signature;
    NiceMock<MockGetBodyInvocations> get_body_invocations;
    NiceMock<MockFindRoot> find_root;
    NiceMock<MockGetSlack> get_slack;
    NiceMock<MockExtractSyntax> extract_syntax;
    NiceMock<MockExtractRecords> extract_records;
    NiceMock<MockPropagateSteps> propagate_steps;
    cut_extractor<NiceMock<MockFindRegion>, NiceMock<MockFindSignature>, NiceMock<MockGetBodyInvocations>,
                  NiceMock<MockFindRoot>, NiceMock<MockGetSlack>, NiceMock<MockExtractSyntax>,
                  NiceMock<MockExtractRecords>, NiceMock<MockPropagateSteps>>
        sut{find_region, find_signature, get_body_invocations, find_root, get_slack, extract_syntax,
            extract_records, propagate_steps};

    std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{});
    std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(
        function_definition{.name = "helper", .function_type = nullptr, .callable = {}});
    owned_t first_root = registry.make_invocation(syntax, {});
    owned_t second_root = registry.make_invocation(syntax, {});
    owned_t row_a = registry.make_invocation(syntax, {});
    owned_t row_b = registry.make_invocation(syntax, {});
    owned_t row_c = registry.make_invocation(syntax, {});
    owned_t helper_a = registry.make_invocation(syntax, {});
    owned_t helper_b = registry.make_invocation(syntax, {});
    owned_t helper_c = registry.make_invocation(syntax, {});
    std::vector<invocation*> rows{row_a.get(), row_b.get(), row_c.get()};
    cut extracted{.body = syntax.get(), .root = 9, .frontier = {4}};
    cut_region region{.interior = {9}, .edges = {4}, .reads_arguments = true};
    function_signature signature{.parameter_types = {nullptr}, .return_type = nullptr};

    void SetUp() override {
        ON_CALL(get_body_invocations, get_body_invocations(syntax.get())).WillByDefault(ReturnRef(rows));
        ON_CALL(find_root, find_root(Ref(*row_a))).WillByDefault(Return(first_root.get()));
        ON_CALL(find_root, find_root(Ref(*row_b))).WillByDefault(Return(first_root.get()));
        ON_CALL(find_root, find_root(Ref(*row_c))).WillByDefault(Return(second_root.get()));
        ON_CALL(get_slack, get_slack(_)).WillByDefault(Return(10));
        ON_CALL(find_region, find_region(_)).WillByDefault(Return(region));
        ON_CALL(find_signature, find_signature(_, _)).WillByDefault(Return(signature));
        ON_CALL(extract_syntax, extract_syntax(_, _, _, _))
            .WillByDefault([this](const cut&, const cut_region&, const function_signature&, std::string) {
                return extracted_cut{.helper = helper, .helper_body = nullptr,
                                     .planted = planted_call{.call_node = 200, .param_nodes = {}},
                                     .copied = {}, .edge_params = {}};
            });
        ON_CALL(extract_records, extract_records(Ref(*row_a), _, _, _)).WillByDefault(Return(helper_a.get()));
        ON_CALL(extract_records, extract_records(Ref(*row_b), _, _, _)).WillByDefault(Return(helper_b.get()));
        ON_CALL(extract_records, extract_records(Ref(*row_c), _, _, _)).WillByDefault(Return(helper_c.get()));
    }
};

}

TEST_F(CutExtractorTest, TheSyntaxIsExtractedWithTheCutsRegionSignatureAndTheName) {
    EXPECT_CALL(find_region, find_region(extracted)).WillOnce(Return(region));
    EXPECT_CALL(find_signature, find_signature(extracted, region)).WillOnce(Return(signature));
    EXPECT_CALL(extract_syntax, extract_syntax(extracted, region, signature, std::string("named"))).Times(1);
    EXPECT_EQ(sut.try_extract_cut(extracted, "named"), helper);
}

TEST_F(CutExtractorTest, EveryRowsRecordsAreExtractedAndOneCallIsAddedFromTheHelpersInvocation) {
    {
        InSequence ordered;
        EXPECT_CALL(extract_syntax, extract_syntax(_, _, _, _)).Times(1);
        EXPECT_CALL(extract_records, extract_records(Ref(*row_a), extracted, region, _));
        EXPECT_CALL(propagate_steps, propagate_steps(Ref(*helper_a), 1, 0));
        EXPECT_CALL(extract_records, extract_records(Ref(*row_b), extracted, region, _));
        EXPECT_CALL(propagate_steps, propagate_steps(Ref(*helper_b), 1, 0));
        EXPECT_CALL(extract_records, extract_records(Ref(*row_c), extracted, region, _));
        EXPECT_CALL(propagate_steps, propagate_steps(Ref(*helper_c), 1, 0));
    }
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}

TEST_F(CutExtractorTest, ADataRowWithExactlyOneStepPerRowIsEnough) {
    EXPECT_CALL(get_slack, get_slack(first_root.get())).WillRepeatedly(Return(2));
    EXPECT_CALL(get_slack, get_slack(second_root.get())).WillRepeatedly(Return(1));
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}

TEST_F(CutExtractorTest, ADataRowWithFewerStepsThanRowsRefusesAndNothingChanges) {
    EXPECT_CALL(get_slack, get_slack(first_root.get())).WillRepeatedly(Return(1));
    EXPECT_CALL(get_slack, get_slack(second_root.get())).WillRepeatedly(Return(10));
    EXPECT_CALL(extract_syntax, extract_syntax(_, _, _, _)).Times(0);
    EXPECT_CALL(extract_records, extract_records(_, _, _, _)).Times(0);
    EXPECT_CALL(propagate_steps, propagate_steps(_, _, _)).Times(0);
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), nullptr);
}

TEST_F(CutExtractorTest, ABodyNeverInvokedIsExtractedInSyntaxAlone) {
    rows.clear();
    EXPECT_CALL(extract_syntax, extract_syntax(_, _, _, _)).Times(1);
    EXPECT_CALL(extract_records, extract_records(_, _, _, _)).Times(0);
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}
