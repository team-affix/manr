#include <any>
#include <memory>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_replacer.hpp"
#include "infrastructure/invocation_registry.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using owned_t = std::unique_ptr<invocation, invocation_releaser>;

struct MockReplaceSyntax {
    MOCK_METHOD(planted_call, replace_syntax,
                (const cut&, const cut_region&, std::shared_ptr<const function_definition>));
};
struct MockReplaceRecords {
    MOCK_METHOD(void, replace, (invocation&, const cut_region&, const planted_call&, size_t));
    std::vector<record> replace_records(invocation& row, const cut_region& region, const planted_call& planted,
                                        record call_record) {
        replace(row, region, planted, call_record.steps);
        std::vector<record> taken;
        taken.push_back(std::move(taken_next.back()));
        taken_next.pop_back();
        placed.push_back(std::move(call_record));
        return taken;
    }
    std::vector<record> taken_next;
    std::vector<record> placed;
};
struct MockAcceptInvocation {
    MOCK_METHOD(void, accept_invocation, (invocation&));
};
struct MockPropagateSteps {
    MOCK_METHOD(void, propagate_steps, (invocation&, size_t, size_t));
};

// The registry only builds inputs: two rows, each with a call record owning one invocation, and for each a record
// the records replacer will say it took out, which owns an invocation of `taken_body`.
struct CutReplacerTest : public ::testing::Test {
    invocation_registry registry;
    NiceMock<MockReplaceSyntax> replace_syntax;
    NiceMock<MockReplaceRecords> replace_records;
    NiceMock<MockAcceptInvocation> accept_invocation;
    NiceMock<MockPropagateSteps> propagate_steps;
    cut_replacer<NiceMock<MockReplaceSyntax>, NiceMock<MockReplaceRecords>, NiceMock<MockAcceptInvocation>,
                 NiceMock<MockPropagateSteps>>
        sut{replace_syntax, replace_records, accept_invocation, propagate_steps};

    std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{});
    std::shared_ptr<const body> taken_body = std::make_shared<const body>(std::vector<const type*>{});
    std::shared_ptr<const function_definition> candidate = std::make_shared<const function_definition>(
        function_definition{.name = "candidate", .function_type = nullptr, .callable = {}});
    owned_t first_row = registry.make_invocation(syntax, {});
    owned_t second_row = registry.make_invocation(syntax, {});
    planted_call planted{.call_node = 100, .param_nodes = {101}};
    cut_replacement replacement{.replaced = cut{.body = syntax.get(), .root = 9, .frontier = {4}},
                                .region = cut_region{.interior = {9}, .edges = {4}, .reads_arguments = true},
                                .candidate = candidate,
                                .rows = {}};
    invocation* first_made = nullptr;
    invocation* second_made = nullptr;

    void SetUp() override {
        first_made = add_row(first_row.get(), 6, 2);
        second_made = add_row(second_row.get(), 3, 8);
        ON_CALL(replace_syntax, replace_syntax(_, _, _)).WillByDefault(Return(planted));
    }
    invocation* add_row(invocation* row, size_t steps, size_t freed_steps) {
        record call_record{.output = {}, .steps = steps, .subcalls = {}};
        call_record.subcalls.push_back(registry.make_invocation(syntax, {}));
        invocation* const made = call_record.subcalls.front().get();
        replacement.rows.push_back(
            replacement_row{.row = row, .call_record = std::move(call_record), .freed_steps = freed_steps});
        record taken{.output = {}, .steps = 0, .subcalls = {}};
        taken.subcalls.push_back(registry.make_invocation(taken_body, {}));
        replace_records.taken_next.insert(replace_records.taken_next.begin(), std::move(taken));
        return made;
    }
};

}

TEST_F(CutReplacerTest, TheSyntaxIsReplacedOnceByACallToTheCandidate) {
    EXPECT_CALL(replace_syntax, replace_syntax(replacement.replaced, replacement.region, candidate))
        .WillOnce(Return(planted));
    sut.replace_cut(std::move(replacement));
}

TEST_F(CutReplacerTest, EveryRowsRecordsAreReplacedByItsCallRecordAtThePlantedCall) {
    const cut_region region = replacement.region;
    EXPECT_CALL(replace_records, replace(Ref(*first_row), region, planted, 6)).Times(1);
    EXPECT_CALL(replace_records, replace(Ref(*second_row), region, planted, 3)).Times(1);
    sut.replace_cut(std::move(replacement));
    ASSERT_EQ(replace_records.placed.size(), 2u);
    EXPECT_EQ(replace_records.placed[0].subcalls.front().get(), first_made);
    EXPECT_EQ(replace_records.placed[1].subcalls.front().get(), second_made);
}

TEST_F(CutReplacerTest, ARowsInvocationsAreAcceptedAndItsStepsPropagatedBeforeTheNextRow) {
    {
        InSequence ordered;
        EXPECT_CALL(replace_syntax, replace_syntax(_, _, _)).WillOnce(Return(planted));
        EXPECT_CALL(replace_records, replace(Ref(*first_row), _, _, _));
        EXPECT_CALL(accept_invocation, accept_invocation(Ref(*first_made)));
        EXPECT_CALL(propagate_steps, propagate_steps(Ref(*first_row), 6, 2));
        EXPECT_CALL(replace_records, replace(Ref(*second_row), _, _, _));
        EXPECT_CALL(accept_invocation, accept_invocation(Ref(*second_made)));
        EXPECT_CALL(propagate_steps, propagate_steps(Ref(*second_row), 3, 8));
    }
    sut.replace_cut(std::move(replacement));
}

TEST_F(CutReplacerTest, TheRecordsTakenOutAreDroppedOnlyAfterTheLastRow) {
    EXPECT_CALL(propagate_steps, propagate_steps(Ref(*first_row), _, _)).Times(1);
    EXPECT_CALL(propagate_steps, propagate_steps(Ref(*second_row), _, _))
        .WillOnce([this](invocation&, size_t, size_t) {
            EXPECT_EQ(registry.get_scratch_invocations(taken_body.get()).size(), 2u);
        });
    sut.replace_cut(std::move(replacement));
    EXPECT_TRUE(registry.get_scratch_invocations(taken_body.get()).empty());
}

TEST_F(CutReplacerTest, AReplacementWithNoRowsOnlyReplacesTheSyntax) {
    replacement.rows.clear();
    EXPECT_CALL(replace_syntax, replace_syntax(_, _, _)).WillOnce(Return(planted));
    EXPECT_CALL(replace_records, replace(_, _, _, _)).Times(0);
    EXPECT_CALL(accept_invocation, accept_invocation(_)).Times(0);
    EXPECT_CALL(propagate_steps, propagate_steps(_, _, _)).Times(0);
    sut.replace_cut(std::move(replacement));
}
