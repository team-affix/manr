#include <any>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_reader.hpp"
#include "infrastructure/body.hpp"
#include "infrastructure/invocation.hpp"

namespace {

using ::testing::_;
using ::testing::Return;
using ::testing::ReturnRef;

struct MockFindRegion {
    MOCK_METHOD(cut_region, find_region, (const cut&));
};
struct MockFindSignature {
    MOCK_METHOD(function_signature, find_signature, (const cut&, const cut_region&));
};
struct MockGetAcceptedInvocations {
    MOCK_METHOD(const std::vector<invocation*>&, get_accepted_invocations, (const body*));
};
struct MockFindSurvivors {
    MOCK_METHOD(std::vector<invocation*>, find_survivors,
                (const std::vector<invocation*>&, const std::vector<node_id>&));
};
struct MockReadRows {
    MOCK_METHOD(std::vector<cut_row>, read_rows, (const cut&, const cut_region&, const std::vector<invocation*>&));
};

struct CutReaderTest : public ::testing::Test {
    MockFindRegion find_region;
    MockFindSignature find_signature;
    MockGetAcceptedInvocations get_accepted_invocations;
    MockFindSurvivors find_survivors;
    MockReadRows read_rows;
    cut_reader<MockFindRegion, MockFindSignature, MockGetAcceptedInvocations, MockFindSurvivors, MockReadRows> sut{
        find_region, find_signature, get_accepted_invocations, find_survivors, read_rows};

    body syntax{{}};
    invocation row{nullptr, {}};
    invocation removed{nullptr, {}};
    cut read{.body = &syntax, .root = 9, .frontier = {4}};
    cut_region region{.interior = {9}, .edges = {4}, .reads_arguments = true};
    function_signature signature{.parameter_types = {nullptr, nullptr}, .return_type = nullptr};
    std::vector<invocation*> invocations{&row, &removed};
    std::vector<invocation*> survivors{&row};
};

}

TEST_F(CutReaderTest, TheTraceIsTheCutItsRegionItsSignatureAndARowPerSurvivingInvocationOfItsBody) {
    EXPECT_CALL(find_region, find_region(read)).WillOnce(Return(region));
    EXPECT_CALL(find_signature, find_signature(read, region)).WillOnce(Return(signature));
    EXPECT_CALL(get_accepted_invocations, get_accepted_invocations(&syntax)).WillOnce(ReturnRef(invocations));
    EXPECT_CALL(find_survivors, find_survivors(invocations, region.interior)).WillOnce(Return(survivors));
    EXPECT_CALL(read_rows, read_rows(read, region, survivors))
        .WillOnce([this](const cut&, const cut_region&, const std::vector<invocation*>&) {
            std::vector<cut_row> rows;
            rows.push_back(cut_row{.row = &row, .seen = example{.inputs = {}, .output = std::any(3)},
                                   .freed_steps = 6});
            return rows;
        });
    const cut_trace trace = sut.read_cut(read);
    EXPECT_EQ(trace.traced, read);
    EXPECT_EQ(trace.region, region);
    EXPECT_EQ(trace.signature, signature);
    ASSERT_EQ(trace.rows.size(), 1u);
    EXPECT_EQ(trace.rows[0].row, &row);
    EXPECT_EQ(trace.rows[0].freed_steps, 6u);
}
