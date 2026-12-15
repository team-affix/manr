#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/call_inliner.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnPointee;
using ::testing::ReturnRef;

struct MockTryInlineSyntax {
    MOCK_METHOD(std::optional<inlined_call>, try_inline_syntax, (expression&, node_id));
};
struct MockGetRecords {
    MOCK_METHOD(std::vector<record>&, get_records, ());
};
struct MockFindEvaluations {
    MOCK_METHOD(std::vector<evaluation*>, find_evaluations, (record&, const expression*, const std::vector<node_id>&));
};
struct MockInlineRecords {
    MOCK_METHOD(std::vector<record>, inline_records, (evaluation&, node_id, const inlined_call&));
};

// Two trace records: three evaluations of the caller, `first` and `second` under the first record and `third` under
// the second. The call is node 4; inlining it leaves the argument nodes 2 and 1 unread.
struct CallInlinerTest : public ::testing::Test {
    NiceMock<MockTryInlineSyntax> try_inline_syntax;
    NiceMock<MockGetRecords> get_records;
    NiceMock<MockFindEvaluations> find_evaluations;
    NiceMock<MockInlineRecords> inline_records;
    call_inliner<NiceMock<MockTryInlineSyntax>, NiceMock<MockGetRecords>, NiceMock<MockFindEvaluations>,
                 NiceMock<MockInlineRecords>>
        sut{try_inline_syntax, get_records, find_evaluations, inline_records};

    expression caller{.parameter_count = 0, .roots = {4}, .nodes = {}};
    std::shared_ptr<const expression> syntax = std::make_shared<const expression>(caller);
    std::vector<record> records = make_records();
    evaluation first{.expression = syntax, .arguments = {}, .records = {}};
    evaluation second{.expression = syntax, .arguments = {}, .records = {}};
    evaluation third{.expression = syntax, .arguments = {}, .records = {}};
    std::vector<evaluation*> under_first{&first, &second};
    std::vector<evaluation*> under_second{&third};
    inlined_call inlined{.copied = {{52, 100}}, .duplicated = {}, .erased = {2, 1}};

    static std::vector<record> make_records() {
        std::vector<record> made_records;
        made_records.push_back(record{.output = false, .steps = 0, .evaluations = {}});
        made_records.push_back(record{.output = false, .steps = 0, .evaluations = {}});
        return made_records;
    }
    void SetUp() override {
        ON_CALL(try_inline_syntax, try_inline_syntax(_, _)).WillByDefault(Return(std::optional<inlined_call>(inlined)));
        ON_CALL(get_records, get_records()).WillByDefault(ReturnRef(records));
        ON_CALL(find_evaluations, find_evaluations(Ref(records[0]), _, _)).WillByDefault(ReturnPointee(&under_first));
        ON_CALL(find_evaluations, find_evaluations(Ref(records[1]), _, _)).WillByDefault(ReturnPointee(&under_second));
    }
};

}

TEST_F(CallInlinerTest, SyntaxThatCannotBeInlinedChangesNoRecordAndReturnsFalse) {
    EXPECT_CALL(try_inline_syntax, try_inline_syntax(Ref(caller), 4)).WillOnce(Return(std::optional<inlined_call>()));
    EXPECT_CALL(get_records, get_records()).Times(0);
    EXPECT_CALL(find_evaluations, find_evaluations(_, _, _)).Times(0);
    EXPECT_CALL(inline_records, inline_records(_, _, _)).Times(0);
    EXPECT_FALSE(sut.try_inline_call(caller, 4));
}

TEST_F(CallInlinerTest, TheCallersSyntaxIsInlinedAtTheCallNode) {
    EXPECT_CALL(try_inline_syntax, try_inline_syntax(Ref(caller), 4))
        .WillOnce(Return(std::optional<inlined_call>(inlined)));
    EXPECT_TRUE(sut.try_inline_call(caller, 4));
}

TEST_F(CallInlinerTest, TheCallersEvaluationsAreFoundUnderEveryTraceRecordSkippingTheUnreadArguments) {
    EXPECT_CALL(find_evaluations, find_evaluations(Ref(records[0]), &caller, inlined.erased))
        .WillOnce(Return(under_first));
    EXPECT_CALL(find_evaluations, find_evaluations(Ref(records[1]), &caller, inlined.erased))
        .WillOnce(Return(under_second));
    EXPECT_TRUE(sut.try_inline_call(caller, 4));
}

TEST_F(CallInlinerTest, TheCallsRecordsAreInlinedInEveryEvaluationFound) {
    EXPECT_CALL(inline_records, inline_records(Ref(first), 4, inlined)).Times(1);
    EXPECT_CALL(inline_records, inline_records(Ref(second), 4, inlined)).Times(1);
    EXPECT_CALL(inline_records, inline_records(Ref(third), 4, inlined)).Times(1);
    EXPECT_TRUE(sut.try_inline_call(caller, 4));
}

TEST_F(CallInlinerTest, TheSyntaxIsInlinedThenEveryEvaluationFoundBeforeAnyRecordIsInlined) {
    {
        InSequence ordered;
        EXPECT_CALL(try_inline_syntax, try_inline_syntax(_, _)).WillOnce(Return(std::optional<inlined_call>(inlined)));
        EXPECT_CALL(find_evaluations, find_evaluations(Ref(records[0]), _, _)).WillOnce(Return(under_first));
        EXPECT_CALL(find_evaluations, find_evaluations(Ref(records[1]), _, _)).WillOnce(Return(under_second));
        EXPECT_CALL(inline_records, inline_records(Ref(first), _, _));
        EXPECT_CALL(inline_records, inline_records(Ref(second), _, _));
        EXPECT_CALL(inline_records, inline_records(Ref(third), _, _));
    }
    EXPECT_TRUE(sut.try_inline_call(caller, 4));
}

TEST_F(CallInlinerTest, AnEvaluationNotFoundIsLeftAlone) {
    under_first = {&second};
    EXPECT_CALL(inline_records, inline_records(Ref(first), _, _)).Times(0);
    EXPECT_CALL(inline_records, inline_records(Ref(second), _, _)).Times(1);
    EXPECT_CALL(inline_records, inline_records(Ref(third), _, _)).Times(1);
    EXPECT_TRUE(sut.try_inline_call(caller, 4));
}

TEST_F(CallInlinerTest, ACallerNeverEvaluatedIsInlinedInSyntaxAlone) {
    under_first.clear();
    under_second.clear();
    EXPECT_CALL(inline_records, inline_records(_, _, _)).Times(0);
    EXPECT_TRUE(sut.try_inline_call(caller, 4));
}

TEST_F(CallInlinerTest, ATraceWithNoRecordsIsInlinedInSyntaxAlone) {
    records.clear();
    EXPECT_CALL(find_evaluations, find_evaluations(_, _, _)).Times(0);
    EXPECT_CALL(inline_records, inline_records(_, _, _)).Times(0);
    EXPECT_TRUE(sut.try_inline_call(caller, 4));
}
