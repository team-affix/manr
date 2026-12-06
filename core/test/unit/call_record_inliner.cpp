#include <any>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/call_record_inliner.hpp"
#include "infrastructure/invocation_registry.hpp"

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;

// The registry only builds inputs. The row has records at the call 4, at its read argument 3 and at its unread
// arguments 2 and 1. The call's invocation has records at the callee's nodes 50 (a param) and 52, which owns `deep`.
struct CallRecordInlinerTest : public ::testing::Test {
    invocation_registry registry;
    call_record_inliner sut;
    std::shared_ptr<const body> syntax = std::make_shared<const body>(std::vector<const type*>{});
    std::shared_ptr<const body> callee = std::make_shared<const body>(std::vector<const type*>{});
    owned_t row = registry.make_invocation(syntax, {});
    invocation* deep = nullptr;
    inlined_call inlined{.copied = {{52, 100}}, .duplicated = {{3, 101}}, .unread = {2, 1}};

    void SetUp() override {
        owned_t made = registry.make_invocation(callee, {});
        owned_t made_deep = registry.make_invocation(callee, {});
        deep = made_deep.get();
        made->place_record(50, record{.output = 30, .steps = 0, .subcalls = {}});
        made->place_record(52, record{.output = 60, .steps = 5, .subcalls = {}});
        made->attach_subcall(52, std::move(made_deep));
        row->place_record(1, record{.output = 10, .steps = 0, .subcalls = {}});
        row->place_record(2, record{.output = 20, .steps = 4, .subcalls = {}});
        row->place_record(3, record{.output = 30, .steps = 0, .subcalls = {}});
        row->place_record(4, record{.output = 60, .steps = 6, .subcalls = {}});
        row->attach_subcall(4, std::move(made));
    }
};

}

TEST_F(CallRecordInlinerTest, TheCalleesRecordsMoveIntoTheRowUnderTheirCopiesIds) {
    const std::vector<record> taken = sut.inline_records(*row, 4, inlined);
    record& moved = row->get_record(100);
    EXPECT_EQ(std::any_cast<int>(moved.output), 60);
    EXPECT_EQ(moved.steps, 5u);
    ASSERT_EQ(moved.subcalls.size(), 1u);
    EXPECT_EQ(moved.subcalls.front().get(), deep);
}

TEST_F(CallRecordInlinerTest, WhatAMovedRecordOwnsIsSitedInTheRow) {
    const std::vector<record> taken = sut.inline_records(*row, 4, inlined);
    EXPECT_EQ(deep->get_site(), (call_site{.caller = row.get(), .node = 100}));
}

TEST_F(CallRecordInlinerTest, ADuplicatedArgumentNodeGetsItsArgumentsValueAndNoSteps) {
    const std::vector<record> taken = sut.inline_records(*row, 4, inlined);
    EXPECT_EQ(std::any_cast<int>(row->get_record(101).output), 30);
    EXPECT_EQ(row->get_record(101).steps, 0u);
    EXPECT_EQ(std::any_cast<int>(row->get_record(3).output), 30);
}

TEST_F(CallRecordInlinerTest, TheCallsRecordThenTheUnreadArgumentsRecordsAreTakenOut) {
    const std::vector<record> taken = sut.inline_records(*row, 4, inlined);
    ASSERT_EQ(taken.size(), 3u);
    EXPECT_EQ(taken[0].steps, 6u);
    EXPECT_EQ(taken[1].steps, 4u);
    EXPECT_EQ(std::any_cast<int>(taken[2].output), 10);
    EXPECT_EQ(row->get_records().size(), 3u);
}

TEST_F(CallRecordInlinerTest, TheCalleesInvocationLivesUntilTheTakenRecordsAreDropped) {
    {
        const std::vector<record> taken = sut.inline_records(*row, 4, inlined);
        EXPECT_EQ(registry.get_scratch_invocations(callee.get()).size(), 2u);
    }
    EXPECT_EQ(registry.get_scratch_invocations(callee.get()), (std::vector<invocation*>{deep}));
}

TEST_F(CallRecordInlinerTest, ACallRecordThatDoesNotOwnOneInvocationThrowsInDebug) {
    row->place_record(9, record{.output = 1, .steps = 1, .subcalls = {}});
    EXPECT_THROW(sut.inline_records(*row, 9, inlined), std::logic_error);
}
