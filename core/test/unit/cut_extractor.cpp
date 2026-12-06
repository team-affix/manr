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
using ::testing::Truly;
using owned_t = std::unique_ptr<invocation, invocation_releaser>;

struct MockFindRegion {
    MOCK_METHOD(cut_region, find_region, (const cut&));
};
struct MockFindSignature {
    MOCK_METHOD(function_signature, find_signature, (const cut&, const cut_region&));
};
struct MockGetAcceptedInvocations {
    MOCK_METHOD(const std::vector<invocation*>&, get_accepted_invocations, (const body*));
};
struct MockReadRows {
    MOCK_METHOD(std::vector<cut_row>, read_rows, (const cut&, const cut_region&, const std::vector<invocation*>&));
};
struct MockFindRoot {
    MOCK_METHOD(invocation*, find_root, (invocation&));
};
struct MockFindSlack {
    MOCK_METHOD(size_t, find_slack, (const invocation*));
};
struct MockExtractSyntax {
    MOCK_METHOD(extracted_cut, extract_syntax,
                (const cut&, const cut_region&, const function_signature&, std::string));
};
struct MockExtractRecords {
    MOCK_METHOD(void, extract_records, (const cut_row&, const cut_region&, const extracted_cut&));
};
struct MockPropagateSteps {
    MOCK_METHOD(void, propagate_steps, (invocation&, size_t, size_t));
};

// The registry only builds inputs: three invocations of the cut's body, two under the first data row and one under
// the second. The rows reader mock gives one row per invocation.
struct CutExtractorTest : public ::testing::Test {
    invocation_registry registry;
    NiceMock<MockFindRegion> find_region;
    NiceMock<MockFindSignature> find_signature;
    NiceMock<MockGetAcceptedInvocations> get_accepted_invocations;
    NiceMock<MockReadRows> read_rows;
    NiceMock<MockFindRoot> find_root;
    NiceMock<MockFindSlack> find_slack;
    NiceMock<MockExtractSyntax> extract_syntax;
    NiceMock<MockExtractRecords> extract_records;
    NiceMock<MockPropagateSteps> propagate_steps;
    cut_extractor<NiceMock<MockFindRegion>, NiceMock<MockFindSignature>, NiceMock<MockGetAcceptedInvocations>,
                  NiceMock<MockReadRows>, NiceMock<MockFindRoot>, NiceMock<MockFindSlack>,
                  NiceMock<MockExtractSyntax>, NiceMock<MockExtractRecords>, NiceMock<MockPropagateSteps>>
        sut{find_region, find_signature, get_accepted_invocations, read_rows, find_root, find_slack,
            extract_syntax, extract_records, propagate_steps};

    std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{});
    std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(
        function_definition{.name = "helper", .function_type = nullptr, .callable = {}});
    owned_t first_root = registry.make_invocation(syntax, {});
    owned_t second_root = registry.make_invocation(syntax, {});
    owned_t row_a = registry.make_invocation(syntax, {});
    owned_t row_b = registry.make_invocation(syntax, {});
    owned_t row_c = registry.make_invocation(syntax, {});
    std::vector<invocation*> invocations{row_a.get(), row_b.get(), row_c.get()};
    cut extracted{.body = syntax.get(), .root = 9, .frontier = {4}};
    cut_region region{.interior = {9}, .edges = {4}, .reads_arguments = true};
    function_signature signature{.parameter_types = {nullptr}, .return_type = nullptr};

    void SetUp() override {
        ON_CALL(get_accepted_invocations, get_accepted_invocations(syntax.get()))
            .WillByDefault(ReturnRef(invocations));
        ON_CALL(read_rows, read_rows(_, _, _))
            .WillByDefault([](const cut&, const cut_region&, const std::vector<invocation*>& read) {
                std::vector<cut_row> rows;
                for (invocation* const row : read)
                    rows.push_back(cut_row{.row = row, .seen = example{.inputs = {}, .output = {}},
                                           .freed_steps = 0});
                return rows;
            });
        ON_CALL(find_root, find_root(Ref(*row_a))).WillByDefault(Return(first_root.get()));
        ON_CALL(find_root, find_root(Ref(*row_b))).WillByDefault(Return(first_root.get()));
        ON_CALL(find_root, find_root(Ref(*row_c))).WillByDefault(Return(second_root.get()));
        ON_CALL(find_slack, find_slack(_)).WillByDefault(Return(10));
        ON_CALL(find_region, find_region(_)).WillByDefault(Return(region));
        ON_CALL(find_signature, find_signature(_, _)).WillByDefault(Return(signature));
        ON_CALL(extract_syntax, extract_syntax(_, _, _, _))
            .WillByDefault([this](const cut&, const cut_region&, const function_signature&, std::string) {
                return extracted_cut{.helper = helper, .helper_body = nullptr,
                                     .planted = planted_call{.call_node = 200, .param_nodes = {}},
                                     .copied = {}, .edge_params = {}};
            });
    }
    ::testing::Matcher<const cut_row&> row_of(invocation* row) {
        return Truly([row](const cut_row& read) { return read.row == row; });
    }
};

}

TEST_F(CutExtractorTest, TheSyntaxIsExtractedWithTheCutsRegionSignatureAndTheName) {
    EXPECT_CALL(find_region, find_region(extracted)).WillOnce(Return(region));
    EXPECT_CALL(find_signature, find_signature(extracted, region)).WillOnce(Return(signature));
    EXPECT_CALL(extract_syntax, extract_syntax(extracted, region, signature, std::string("named"))).Times(1);
    EXPECT_EQ(sut.try_extract_cut(extracted, "named"), helper);
}

TEST_F(CutExtractorTest, ARowIsReadForEveryInvocationOfTheCutsBody) {
    EXPECT_CALL(read_rows, read_rows(extracted, region, invocations)).Times(1);
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}

TEST_F(CutExtractorTest, EveryRowsRecordsAreExtractedAndOneCallIsAddedAboveIt) {
    {
        InSequence ordered;
        EXPECT_CALL(extract_syntax, extract_syntax(_, _, _, _)).Times(1);
        EXPECT_CALL(extract_records, extract_records(row_of(row_a.get()), region, _));
        EXPECT_CALL(propagate_steps, propagate_steps(Ref(*row_a), 1, 0));
        EXPECT_CALL(extract_records, extract_records(row_of(row_b.get()), region, _));
        EXPECT_CALL(propagate_steps, propagate_steps(Ref(*row_b), 1, 0));
        EXPECT_CALL(extract_records, extract_records(row_of(row_c.get()), region, _));
        EXPECT_CALL(propagate_steps, propagate_steps(Ref(*row_c), 1, 0));
    }
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}

TEST_F(CutExtractorTest, ADataRowWithExactlyOneStepPerRowIsEnough) {
    EXPECT_CALL(find_slack, find_slack(first_root.get())).WillRepeatedly(Return(2));
    EXPECT_CALL(find_slack, find_slack(second_root.get())).WillRepeatedly(Return(1));
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}

TEST_F(CutExtractorTest, ADataRowWithFewerStepsThanRowsRefusesAndNothingChanges) {
    EXPECT_CALL(find_slack, find_slack(first_root.get())).WillRepeatedly(Return(1));
    EXPECT_CALL(find_slack, find_slack(second_root.get())).WillRepeatedly(Return(10));
    EXPECT_CALL(extract_syntax, extract_syntax(_, _, _, _)).Times(0);
    EXPECT_CALL(extract_records, extract_records(_, _, _)).Times(0);
    EXPECT_CALL(propagate_steps, propagate_steps(_, _, _)).Times(0);
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), nullptr);
}

TEST_F(CutExtractorTest, ABodyNeverInvokedIsExtractedInSyntaxAlone) {
    invocations.clear();
    EXPECT_CALL(extract_syntax, extract_syntax(_, _, _, _)).Times(1);
    EXPECT_CALL(extract_records, extract_records(_, _, _)).Times(0);
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), helper);
}
