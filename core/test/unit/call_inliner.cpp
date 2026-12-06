#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/call_inliner.hpp"
#include "infrastructure/invocation_registry.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;
using owned_t = std::unique_ptr<invocation, invocation_releaser>;

struct MockTryInlineSyntax {
    MOCK_METHOD(std::optional<inlined_call>, try_inline_syntax, (body&, node_id));
};
struct MockInlineRecords {
    MOCK_METHOD(void, inline_row, (invocation&, node_id, const inlined_call&));
    std::vector<record> inline_records(invocation& row, node_id call_node, const inlined_call& inlined) {
        inline_row(row, call_node, inlined);
        std::vector<record> taken;
        taken.push_back(record{.output = {}, .steps = 40, .subcalls = {}});
        taken.back().subcalls.push_back(std::move(owned_next.back()));
        owned_next.pop_back();
        for (const node_id erased : inlined.unread)
            taken.push_back(row.take_record(erased));
        return taken;
    }
    std::vector<owned_t> owned_next;
};
struct MockGetAcceptedInvocations {
    MOCK_METHOD(const std::vector<invocation*>&, get_accepted_invocations, (const body*));
};
struct MockFindSurvivors {
    MOCK_METHOD(std::vector<invocation*>, find_survivors,
                (const std::vector<invocation*>&, const std::vector<node_id>&));
};
struct MockPropagateSteps {
    MOCK_METHOD(void, propagate_steps, (invocation&, size_t, size_t));
};

// The registry only builds inputs: two rows of the caller, and for each an invocation that the records the records
// inliner says it took out will own. Each row has records at the unread nodes 2 and 1, of 3 and 4 steps, which the
// records inliner mock takes out as the real one does.
struct CallInlinerTest : public ::testing::Test {
    invocation_registry registry;
    NiceMock<MockTryInlineSyntax> try_inline_syntax;
    NiceMock<MockInlineRecords> inline_records;
    NiceMock<MockGetAcceptedInvocations> get_accepted_invocations;
    NiceMock<MockFindSurvivors> find_survivors;
    NiceMock<MockPropagateSteps> propagate_steps;
    call_inliner<NiceMock<MockTryInlineSyntax>, NiceMock<MockInlineRecords>, NiceMock<MockGetAcceptedInvocations>,
                 NiceMock<MockFindSurvivors>, NiceMock<MockPropagateSteps>>
        sut{try_inline_syntax, inline_records, get_accepted_invocations, find_survivors, propagate_steps};

    std::shared_ptr<body> caller = std::make_shared<body>(std::vector<const type*>{});
    std::shared_ptr<const body> taken_body = std::make_shared<const body>(std::vector<const type*>{});
    owned_t first_row = registry.make_invocation(caller, {});
    owned_t second_row = registry.make_invocation(caller, {});
    std::vector<invocation*> rows{first_row.get(), second_row.get()};
    inlined_call inlined{.copied = {{52, 100}}, .duplicated = {}, .unread = {2, 1}};

    void SetUp() override {
        inline_records.owned_next.push_back(registry.make_invocation(taken_body, {}));
        inline_records.owned_next.push_back(registry.make_invocation(taken_body, {}));
        for (invocation* const row : rows) {
            row->place_record(2, record{.output = {}, .steps = 3, .subcalls = {}});
            row->place_record(1, record{.output = {}, .steps = 4, .subcalls = {}});
        }
        ON_CALL(try_inline_syntax, try_inline_syntax(_, _)).WillByDefault(Return(std::optional<inlined_call>(inlined)));
        ON_CALL(get_accepted_invocations, get_accepted_invocations(caller.get())).WillByDefault(ReturnRef(rows));
        ON_CALL(find_survivors, find_survivors(_, _))
            .WillByDefault([](const std::vector<invocation*>& invocations, const std::vector<node_id>&) {
                return invocations;
            });
    }
};

}

TEST_F(CallInlinerTest, SyntaxThatCannotBeInlinedChangesNoRecordAndReturnsFalse) {
    EXPECT_CALL(try_inline_syntax, try_inline_syntax(Ref(*caller), 4)).WillOnce(Return(std::optional<inlined_call>()));
    EXPECT_CALL(inline_records, inline_row(_, _, _)).Times(0);
    EXPECT_CALL(propagate_steps, propagate_steps(_, _, _)).Times(0);
    EXPECT_FALSE(sut.try_inline_call(*caller, 4));
}

TEST_F(CallInlinerTest, TheCallsRecordsAreInlinedInEveryInvocationOfTheCaller) {
    EXPECT_CALL(inline_records, inline_row(Ref(*first_row), 4, inlined)).Times(1);
    EXPECT_CALL(inline_records, inline_row(Ref(*second_row), 4, inlined)).Times(1);
    EXPECT_TRUE(sut.try_inline_call(*caller, 4));
}

TEST_F(CallInlinerTest, EachRowLosesOneCallAndWhatItsUnreadArgumentsSpent) {
    EXPECT_CALL(propagate_steps, propagate_steps(Ref(*first_row), 0, 8)).Times(1);
    EXPECT_CALL(propagate_steps, propagate_steps(Ref(*second_row), 0, 8)).Times(1);
    EXPECT_TRUE(sut.try_inline_call(*caller, 4));
}

TEST_F(CallInlinerTest, TheSyntaxIsInlinedBeforeAnyRecordAndEachRowIsPropagatedInTurn) {
    {
        InSequence ordered;
        EXPECT_CALL(try_inline_syntax, try_inline_syntax(_, _)).WillOnce(Return(std::optional<inlined_call>(inlined)));
        EXPECT_CALL(inline_records, inline_row(Ref(*first_row), _, _));
        EXPECT_CALL(propagate_steps, propagate_steps(Ref(*first_row), _, _));
        EXPECT_CALL(inline_records, inline_row(Ref(*second_row), _, _));
        EXPECT_CALL(propagate_steps, propagate_steps(Ref(*second_row), _, _));
    }
    EXPECT_TRUE(sut.try_inline_call(*caller, 4));
}

TEST_F(CallInlinerTest, TheRecordsTakenOutAreDroppedOnlyAfterTheLastRow) {
    EXPECT_CALL(propagate_steps, propagate_steps(Ref(*first_row), _, _)).Times(1);
    EXPECT_CALL(propagate_steps, propagate_steps(Ref(*second_row), _, _))
        .WillOnce([this](invocation&, size_t, size_t) {
            EXPECT_EQ(registry.get_scratch_invocations(taken_body.get()).size(), 2u);
        });
    EXPECT_TRUE(sut.try_inline_call(*caller, 4));
    EXPECT_TRUE(registry.get_scratch_invocations(taken_body.get()).empty());
}

TEST_F(CallInlinerTest, TheUnreadArgumentsStepsAreReadBeforeTheirRecordsAreTakenOut) {
    EXPECT_CALL(propagate_steps, propagate_steps(Ref(*first_row), 0, 8)).Times(1);
    EXPECT_CALL(propagate_steps, propagate_steps(Ref(*second_row), 0, 8)).Times(1);
    EXPECT_TRUE(sut.try_inline_call(*caller, 4));
    EXPECT_TRUE(first_row->get_records().empty());
}

TEST_F(CallInlinerTest, AnInvocationMadeUnderAnUnreadArgumentIsLeftAlone) {
    EXPECT_CALL(find_survivors, find_survivors(rows, inlined.unread))
        .WillOnce(Return(std::vector<invocation*>{second_row.get()}));
    EXPECT_CALL(inline_records, inline_row(Ref(*second_row), _, _)).Times(1);
    EXPECT_CALL(inline_records, inline_row(Ref(*first_row), _, _)).Times(0);
    EXPECT_CALL(propagate_steps, propagate_steps(Ref(*second_row), _, _)).Times(1);
    EXPECT_TRUE(sut.try_inline_call(*caller, 4));
}

TEST_F(CallInlinerTest, ACallerNeverInvokedIsInlinedInSyntaxAlone) {
    rows.clear();
    EXPECT_CALL(inline_records, inline_row(_, _, _)).Times(0);
    EXPECT_TRUE(sut.try_inline_call(*caller, 4));
}
