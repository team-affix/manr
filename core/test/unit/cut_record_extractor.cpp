#include <any>
#include <memory>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_record_extractor.hpp"
#include "infrastructure/invocation_registry.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using owned_t = std::unique_ptr<invocation, invocation_releaser>;

struct MockReplaceRecords {
    MOCK_METHOD(void, replace, (invocation&, const cut_region&, const planted_call&));
    std::vector<record> replace_records(invocation& row, const cut_region& region, const planted_call& planted,
                                        record call_record) {
        replace(row, region, planted);
        std::vector<record> taken;
        for (const node_id inside : region.interior)
            taken.push_back(row.take_record(inside));
        row.place_record(planted.call_node, std::move(call_record));
        return taken;
    }
};
struct MockMakeInvocation {
    MOCK_METHOD(owned_t, make_invocation, (std::shared_ptr<const body>, std::vector<std::any>));
};
struct MockSetAccepted {
    MOCK_METHOD(void, set_accepted, (invocation*));
};

// The registry only builds inputs. The row has records at the interior 10 and 11, which owns `deep`. The cut row says
// what the cut saw (two edges, then two arguments), gave, and freed. The records replacer mock takes the interior
// out and places the call record, as the real one does. The helper's copies are 100 and 101 and its edge params 102
// and 103.
struct CutRecordExtractorTest : public ::testing::Test {
    invocation_registry registry;
    NiceMock<MockReplaceRecords> replace_records;
    NiceMock<MockMakeInvocation> make_invocation;
    NiceMock<MockSetAccepted> set_accepted;
    cut_record_extractor<NiceMock<MockReplaceRecords>, NiceMock<MockMakeInvocation>, NiceMock<MockSetAccepted>> sut{
        replace_records, make_invocation, set_accepted};

    std::shared_ptr<const body> syntax = std::make_shared<const body>(std::vector<const type*>{});
    std::shared_ptr<const body> helper_body = std::make_shared<const body>(std::vector<const type*>{});
    owned_t row = registry.make_invocation(syntax, {});
    invocation* deep = nullptr;
    cut_region region{.interior = {10, 11}, .edges = {12, 13}, .reads_arguments = true};
    cut_row row_read{.row = row.get(),
                     .seen = example{.inputs = {std::any(30), std::any(40), std::any(7), std::any(8)},
                                     .output = std::any(1)},
                     .freed_steps = 7};
    extracted_cut made{.helper = nullptr,
                       .helper_body = helper_body,
                       .planted = planted_call{.call_node = 200, .param_nodes = {}},
                       .copied = {{10, 100}, {11, 101}},
                       .edge_params = {102, 103}};

    void SetUp() override {
        owned_t made_deep = registry.make_invocation(syntax, {});
        deep = made_deep.get();
        row->place_record(10, record{.output = 1, .steps = 3, .subcalls = {}});
        row->place_record(11, record{.output = 2, .steps = 4, .subcalls = {}});
        row->attach_subcall(11, std::move(made_deep));
        ON_CALL(make_invocation, make_invocation(_, _))
            .WillByDefault([this](std::shared_ptr<const body> callee, std::vector<std::any> arguments) {
                return registry.make_invocation(std::move(callee), std::move(arguments));
            });
    }
    invocation& helper_row() { return *row->get_record(200).subcalls.front(); }
};

}

TEST_F(CutRecordExtractorTest, TheCallRecordGivesWhatTheCutGaveAndTakesOneCallAndTheInteriorsSteps) {
    EXPECT_CALL(replace_records, replace(Ref(*row), region, made.planted)).Times(1);
    sut.extract_records(row_read, region, made);
    EXPECT_EQ(std::any_cast<int>(row->get_record(200).output), 1);
    EXPECT_EQ(row->get_record(200).steps, 8u);
}

TEST_F(CutRecordExtractorTest, TheHelperIsInvokedOnWhatTheCutSaw) {
    EXPECT_CALL(make_invocation, make_invocation(helper_body, _)).Times(1);
    sut.extract_records(row_read, region, made);
    ASSERT_EQ(helper_row().get_arguments().size(), 4u);
    EXPECT_EQ(std::any_cast<int>(helper_row().get_arguments()[0]), 30);
    EXPECT_EQ(std::any_cast<int>(helper_row().get_arguments()[3]), 8);
}

TEST_F(CutRecordExtractorTest, TheInteriorsRecordsMoveIntoTheHelpersInvocationUnderTheirCopiesIds) {
    sut.extract_records(row_read, region, made);
    EXPECT_EQ(std::any_cast<int>(helper_row().get_record(100).output), 1);
    EXPECT_EQ(helper_row().get_record(100).steps, 3u);
    EXPECT_EQ(std::any_cast<int>(helper_row().get_record(101).output), 2);
    ASSERT_EQ(helper_row().get_record(101).subcalls.size(), 1u);
    EXPECT_EQ(helper_row().get_record(101).subcalls.front().get(), deep);
    EXPECT_EQ(deep->get_site(), (call_site{.caller = &helper_row(), .node = 101}));
}

TEST_F(CutRecordExtractorTest, TheHelpersEdgeParamsGetTheEdgesOutputsAndNoSteps) {
    sut.extract_records(row_read, region, made);
    EXPECT_EQ(std::any_cast<int>(helper_row().get_record(102).output), 30);
    EXPECT_EQ(std::any_cast<int>(helper_row().get_record(103).output), 40);
    EXPECT_EQ(helper_row().get_record(102).steps, 0u);
    EXPECT_EQ(helper_row().get_records().size(), 4u);
}

TEST_F(CutRecordExtractorTest, TheCallRecordOwnsTheHelpersInvocation) {
    sut.extract_records(row_read, region, made);
    ASSERT_EQ(row->get_record(200).subcalls.size(), 1u);
    EXPECT_EQ(helper_row().get_site(), (call_site{.caller = row.get(), .node = 200}));
    EXPECT_EQ(helper_row().get_callee(), helper_body);
}

TEST_F(CutRecordExtractorTest, TheHelpersInvocationAloneIsSetAccepted) {
    invocation* accepted = nullptr;
    EXPECT_CALL(set_accepted, set_accepted(_)).WillOnce(::testing::SaveArg<0>(&accepted));
    sut.extract_records(row_read, region, made);
    EXPECT_EQ(accepted, &helper_row());
}

TEST_F(CutRecordExtractorTest, NothingIsDestroyed) {
    sut.extract_records(row_read, region, made);
    EXPECT_EQ(registry.get_scratch_invocations(syntax.get()).size(), 2u);
    EXPECT_EQ(registry.get_scratch_invocations(helper_body.get()).size(), 1u);
}
