#include <any>
#include <memory>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/cut_record_replacer.hpp"
#include "infrastructure/invocation_registry.hpp"

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;

// The registry only builds inputs. The row has records at the interior 10 and 11 and at the edge 12.
struct CutRecordReplacerTest : public ::testing::Test {
    invocation_registry registry;
    cut_record_replacer sut;
    std::shared_ptr<const body> syntax = std::make_shared<const body>(std::vector<const type*>{});
    owned_t row = registry.make_invocation(syntax, {std::any(7), std::any(8)});
    cut_region region{.interior = {10, 11}, .edges = {12}, .reads_arguments = true};
    planted_call planted{.call_node = 100, .param_nodes = {101, 102}};

    void SetUp() override {
        row->place_record(10, record{.output = 1, .steps = 3, .subcalls = {}});
        row->place_record(11, record{.output = 2, .steps = 4, .subcalls = {}});
        row->place_record(12, record{.output = 3, .steps = 5, .subcalls = {}});
        row->attach_subcall(11, registry.make_invocation(syntax, {}));
    }
    record make_call_record() {
        record call_record{.output = 1, .steps = 9, .subcalls = {}};
        call_record.subcalls.push_back(registry.make_invocation(syntax, {}));
        return call_record;
    }
};

}

TEST_F(CutRecordReplacerTest, TheInteriorsRecordsAreTakenOutInOrderWithWhatTheyOwn) {
    const invocation* const owned = row->get_record(11).subcalls.front().get();
    const std::vector<record> taken = sut.replace_records(*row, region, planted, make_call_record());
    ASSERT_EQ(taken.size(), 2u);
    EXPECT_EQ(std::any_cast<int>(taken[0].output), 1);
    EXPECT_EQ(std::any_cast<int>(taken[1].output), 2);
    ASSERT_EQ(taken[1].subcalls.size(), 1u);
    EXPECT_EQ(taken[1].subcalls.front().get(), owned);
    EXPECT_FALSE(row->get_records().contains(10));
    EXPECT_FALSE(row->get_records().contains(11));
}

TEST_F(CutRecordReplacerTest, NothingIsDestroyedWhileTheTakenRecordsAreHeld) {
    const std::vector<record> taken = sut.replace_records(*row, region, planted, make_call_record());
    EXPECT_EQ(registry.get_scratch_invocations(syntax.get()).size(), 3u);
}

TEST_F(CutRecordReplacerTest, TheCallNodeGetsTheCallRecordAndOwnsItsInvocations) {
    record call_record = make_call_record();
    const invocation* const made = call_record.subcalls.front().get();
    const std::vector<record> taken = sut.replace_records(*row, region, planted, std::move(call_record));
    record& placed = row->get_record(100);
    EXPECT_EQ(std::any_cast<int>(placed.output), 1);
    EXPECT_EQ(placed.steps, 9u);
    ASSERT_EQ(placed.subcalls.size(), 1u);
    EXPECT_EQ(placed.subcalls.front().get(), made);
    EXPECT_EQ(made->get_site(), (call_site{.caller = row.get(), .node = 100}));
}

TEST_F(CutRecordReplacerTest, EachParamNodeGetsItsArgumentAndNoSteps) {
    const std::vector<record> taken = sut.replace_records(*row, region, planted, make_call_record());
    EXPECT_EQ(std::any_cast<int>(row->get_record(101).output), 7);
    EXPECT_EQ(std::any_cast<int>(row->get_record(102).output), 8);
    EXPECT_EQ(row->get_record(101).steps, 0u);
    EXPECT_TRUE(row->get_record(102).subcalls.empty());
}

TEST_F(CutRecordReplacerTest, TheEdgesRecordsStay) {
    const std::vector<record> taken = sut.replace_records(*row, region, planted, make_call_record());
    EXPECT_EQ(std::any_cast<int>(row->get_record(12).output), 3);
    EXPECT_EQ(row->get_records().size(), 4u);
}

TEST_F(CutRecordReplacerTest, WithNoParamNodesOnlyTheCallRecordIsPlaced) {
    planted.param_nodes.clear();
    const std::vector<record> taken = sut.replace_records(*row, region, planted, make_call_record());
    EXPECT_EQ(row->get_records().size(), 2u);
}
