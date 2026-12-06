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
using ::testing::InSequence;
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
struct MockAcceptInvocation {
    MOCK_METHOD(void, accept_invocation, (invocation*));
};

// The registry only builds inputs. The row has records at the interior 10 (the cut's root) and 11, which owns `deep`,
// and at the edges 12 and 13. The records replacer mock takes the interior out and places the call record, as the
// real one does. The helper's copies are 100 and 101 and its edge params 102 and 103.
struct CutRecordExtractorTest : public ::testing::Test {
    invocation_registry registry;
    NiceMock<MockReplaceRecords> replace_records;
    NiceMock<MockMakeInvocation> make_invocation;
    NiceMock<MockAcceptInvocation> accept_invocation;
    cut_record_extractor<NiceMock<MockReplaceRecords>, NiceMock<MockMakeInvocation>, NiceMock<MockAcceptInvocation>>
        sut{replace_records, make_invocation, accept_invocation};

    std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{});
    std::shared_ptr<const body> helper_body = std::make_shared<const body>(std::vector<const type*>{});
    owned_t row = registry.make_invocation(syntax, {std::any(7), std::any(8)});
    invocation* deep = nullptr;
    cut extracted{.body = syntax.get(), .root = 10, .frontier = {12, 13}};
    cut_region region{.interior = {10, 11}, .edges = {12, 13}, .reads_arguments = true};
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
        row->place_record(12, record{.output = 30, .steps = 50, .subcalls = {}});
        row->place_record(13, record{.output = 40, .steps = 60, .subcalls = {}});
        row->attach_subcall(11, std::move(made_deep));
        ON_CALL(make_invocation, make_invocation(_, _))
            .WillByDefault([this](std::shared_ptr<const body> callee, std::vector<std::any> arguments) {
                return registry.make_invocation(std::move(callee), std::move(arguments));
            });
    }
};

}

TEST_F(CutRecordExtractorTest, TheHelperIsInvokedOnTheEdgesOutputsThenTheRowsArguments) {
    EXPECT_CALL(make_invocation, make_invocation(helper_body, _)).Times(1);
    invocation* const helper_row = sut.extract_records(*row, extracted, region, made);
    ASSERT_EQ(helper_row->get_arguments().size(), 4u);
    EXPECT_EQ(std::any_cast<int>(helper_row->get_arguments()[0]), 30);
    EXPECT_EQ(std::any_cast<int>(helper_row->get_arguments()[1]), 40);
    EXPECT_EQ(std::any_cast<int>(helper_row->get_arguments()[2]), 7);
    EXPECT_EQ(std::any_cast<int>(helper_row->get_arguments()[3]), 8);
}

TEST_F(CutRecordExtractorTest, ACutThatDoesNotReadArgumentsInvokesTheHelperOnTheEdgesAlone) {
    region.reads_arguments = false;
    EXPECT_EQ(sut.extract_records(*row, extracted, region, made)->get_arguments().size(), 2u);
}

TEST_F(CutRecordExtractorTest, TheCallRecordGivesWhatTheCutGaveAndCountsTheInteriorsSteps) {
    EXPECT_CALL(replace_records, replace(Ref(*row), region, made.planted)).Times(1);
    sut.extract_records(*row, extracted, region, made);
    EXPECT_EQ(std::any_cast<int>(row->get_record(200).output), 1);
    EXPECT_EQ(row->get_record(200).steps, 7u);
}

TEST_F(CutRecordExtractorTest, TheInteriorsRecordsMoveIntoTheHelpersInvocationUnderTheirCopiesIds) {
    invocation* const helper_row = sut.extract_records(*row, extracted, region, made);
    EXPECT_EQ(std::any_cast<int>(helper_row->get_record(100).output), 1);
    EXPECT_EQ(helper_row->get_record(100).steps, 3u);
    EXPECT_EQ(std::any_cast<int>(helper_row->get_record(101).output), 2);
    ASSERT_EQ(helper_row->get_record(101).subcalls.size(), 1u);
    EXPECT_EQ(helper_row->get_record(101).subcalls.front().get(), deep);
    EXPECT_EQ(deep->get_site(), (call_site{.caller = helper_row, .node = 101}));
}

TEST_F(CutRecordExtractorTest, TheHelpersEdgeParamsGetTheEdgesOutputsAndNoSteps) {
    invocation* const helper_row = sut.extract_records(*row, extracted, region, made);
    EXPECT_EQ(std::any_cast<int>(helper_row->get_record(102).output), 30);
    EXPECT_EQ(std::any_cast<int>(helper_row->get_record(103).output), 40);
    EXPECT_EQ(helper_row->get_record(102).steps, 0u);
    EXPECT_EQ(helper_row->get_records().size(), 4u);
}

TEST_F(CutRecordExtractorTest, TheCallRecordOwnsTheHelpersInvocation) {
    invocation* const helper_row = sut.extract_records(*row, extracted, region, made);
    ASSERT_EQ(row->get_record(200).subcalls.size(), 1u);
    EXPECT_EQ(row->get_record(200).subcalls.front().get(), helper_row);
    EXPECT_EQ(helper_row->get_site(), (call_site{.caller = row.get(), .node = 200}));
}

TEST_F(CutRecordExtractorTest, TheHelpersInvocationIsAcceptedWhileItIsStillEmpty) {
    EXPECT_CALL(accept_invocation, accept_invocation(_)).WillOnce([](invocation* accepted) {
        EXPECT_TRUE(accepted->get_records().empty());
    });
    sut.extract_records(*row, extracted, region, made);
}

TEST_F(CutRecordExtractorTest, NothingIsDestroyed) {
    sut.extract_records(*row, extracted, region, made);
    EXPECT_EQ(registry.get_scratch_invocations(syntax.get()).size(), 2u);
    EXPECT_EQ(registry.get_scratch_invocations(helper_body.get()).size(), 1u);
}
